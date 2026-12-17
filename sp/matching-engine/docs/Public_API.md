# Public API

The TCP gateway accepts newline-delimited text commands. A connection must authenticate before submitting order commands.

## Authentication

The first command on a connection must be:

```text
AUTH <account_id> <account_token>
```

A successful response is `OK AUTHENTICATED`. Credentials are configured by the server, not chosen by the client. The account ID in every later order command must match the authenticated session account.

**Security limitation:** this prototype sends credentials in plaintext over TCP. Bind to loopback or a trusted network only. Do not expose it publicly until TLS and a proper credential-management mechanism are implemented.

## Order commands

```text
NEW <account_id> <order_id> <BUY|SELL> <price> <quantity>
CANCEL <account_id> <order_id>
```

Examples:

```text
AUTH 1 example-token
NEW 1 101 BUY 10500 10
CANCEL 1 101
```

`account_id` must match the authenticated connection. The request processor independently verifies order ownership for cancellation and replacement operations.

## Pre-trade risk configuration

The matching processor accepts a `RiskConfig` when constructed:

```cpp
RequestProcessor processor(RiskConfig{max_order_size, max_position});
```

`max_order_size` limits the quantity of one new or replacement order.
`max_position` limits the account's projected long or short exposure, including
filled net position and remaining quantities in resting orders. Rejections are
returned as `MAX_ORDER_SIZE_EXCEEDED` or `POSITION_LIMIT_EXCEEDED`. The
default prototype limits are 1,000,000 units per order and 10,000,000 units of
position. Configuration requires both limits to be positive, the order limit
not to exceed the position limit, and the position limit to fit the processor's
  signed 64-bit position representation. Specifically, `max_position` must not
  exceed `INT64_MAX / 2`, as required by the processor's overflow-safe risk arithmetic.

## Gateway behavior

- Non-blocking sockets and `poll()` multiplex multiple client connections.
- A client with an incomplete line does not block other clients.
- Per-connection and per-account strategies implement `IRateLimiter`. Select
  `RateLimiterStrategy::TokenBucket` or `RateLimiterStrategy::FixedWindow` by
  commenting/uncommenting the corresponding fields in `src/tcp_gateway_main.cpp`,
  then rebuild. Keep one selection active for the connection and one for the account.
  The Director uses a plain or metrics Builder to construct the required factories.
- After AUTH each session owns an `AccountRequestProxy` behind
  `IRequestSubmissionService`. It rejects account mismatches before delegating to
  `WorkerRequestSubmissionService`, which performs non-blocking queue admission.
  `Queued` is an internal admission result; TCP OK is sent only after processing.
- The submitted executable selects `FixedWindow`: 10 messages per one-second
  connection window and 50 per one-second account window. Selecting `TokenBucket`
  instead uses capacities 10/50 and refill rates 5/20 tokens per second.
  A `TcpGateway` constructed without explicit factories defaults to `TokenBucket`.
  The connection limiter applies to every complete line, including authentication
  and malformed commands; the account limiter applies after authentication.
- Account-level limiters survive disconnects for the lifetime of the gateway process.
- The gateway event loop handles socket I/O, authentication, parsing and ingress rate limits. It submits valid requests to a bounded FIFO request queue without waiting for capacity.
- A dedicated single matching worker is the only thread that calls `RequestProcessor::process()`. It preserves one ordered mutation path for the order book, request cache, audit history and sequence counters.
- The default request queue capacity is 1,024 and can be changed through `GatewayConfig::request_queue_capacity`. A full queue returns `ERROR SERVER_BUSY`; the gateway never blocks waiting for request-queue space.
- Worker completions are transferred through a bounded completion queue. Linux `eventfd` wakes the gateway's `poll()` loop when results are ready.
- Each connection has a logical client ID independent of its socket descriptor. Responses are also sequenced per connection, so an immediate overload rejection cannot overtake an earlier request still being processed.
- On graceful shutdown, the gateway stops accepting new work, closes the request queue, drains already accepted requests and routes their completions. Final socket writes are best-effort so a client that stops reading cannot prevent server shutdown.
- Output and out-of-order pending responses are bounded per client to prevent a slow reader from causing unbounded memory growth.

## Audit and deterministic rejection records

`RequestProcessor::audit_log()` exposes an append-only in-memory audit sequence.
It records each in-order processor command, including business and risk
rejections, with request ID, command sequence, account ID, payload and result.
Retries with the same request ID and payload return the cached result without
creating a second audit entry. Transport-level failures (authentication,
  malformed framing, gateway rate-limit rejection and `SERVER_BUSY` queue
admission rejection) occur before the processor and are not part of this
deterministic command audit.

The audit log is currently in memory only. It is not a durable compliance log.
A production-grade implementation would need append-only persistence, recovery,
retention, access controls and tamper-evidence. Replay recordings now include
the risk configuration in their input checksum; replay with different limits is
rejected as a configuration/input mismatch.

## Order-book observers

`RequestProcessor` owns the authoritative `OrderBook` and an `OrderBookPublisher`
referencing that same book. After a successful new, cancel or replace operation,
the publisher compares before/after snapshots and notifies `IOrderBookObserver`
instances through `on_delta()`. Rejected commands and cached retries do not
publish a new delta.

`MatchingEngineApplication` initializes an `OrderBookSubscriber` with
`processor.snapshot()` and registers a `MessageChannelSimulator` in `Immediate`
mode. Deltas from TCP requests therefore update the replica synchronously on the
matching worker thread. `Manual` mode remains available for simulating delayed,
dropped, reordered and duplicate delivery.

Call `subscribe()`, `unsubscribe()` and `snapshot()` only before the worker starts
or after it stops and joins. Observers are non-owning registrations and must
outlive their subscription. Synchronous callbacks must not re-enter the processor.

## Building the submitted version

From the matching-engine directory, with Linux, C++20 and CMake 3.20 or newer:

```bash
cmake -S . -B build
cmake --build build -j$(nproc)
```

The project was developed with tests, but tests and benchmarks are not included
in this submission. Building the submitted applications requires no GoogleTest
or other external C++ library.

## Current limitations / next work

- Credentials are configured in memory and authentication is not encrypted; use TLS and a secure credential store before deployment.
- Account rate-limit state is in-memory and resets on process restart.
- The account credential map is static for the gateway lifetime; account provisioning/rotation is not implemented.
- `poll()` and Linux `eventfd` are suitable for this Linux prototype and moderate connection counts; a larger deployment may need `epoll`/`io_uring` and explicit connection lifecycle/metrics.
- Request IDs are assigned by the gateway process, not supplied by clients. Durable idempotency across restarts is not implemented.
- There is intentionally one matching worker. Adding more workers would require partitioning or redesigning the order-book state and its global sequencing semantics; simply increasing thread count would be unsafe.
- The completion queue can backpressure the matching worker if the gateway cannot drain results. This does not block the gateway event loop on request admission, but sustained slow-client pressure still needs operational policies and metrics.
- The in-memory audit log and request cache currently grow for the lifetime of the processor; durable storage and retention/compaction remain future work.
- Observer deltas are computed from full snapshots, and the demonstration replica
  is updated synchronously. A larger engine would need incremental deltas and an
  explicit policy for slow or failing observers.
