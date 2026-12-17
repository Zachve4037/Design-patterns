# Demonštrácia aplikácie krok po kroku

Príkazy sú pre Bash v Linuxe alebo Ubuntu vo WSL. Priprav si tri terminály: server, klient a pomocné ukážky. Začni s čerstvo spusteným serverom, aby bola kniha prázdna.

## 1. Predstav projekt

„Ukážem TCP prijatie objednávok, autentifikáciu, párovanie a validáciu. Potom cez API jadra ukážem REPLACE, opakovanie požiadavky, replikáciu, replay a binárny kodek. Na záver ukážem umiestnenie vzorov v kóde.“

## 2. Zostav aplikáciu

Z koreňa repozitára:

```bash
cd sp/matching-engine
cmake -S . -B build-obhajoba
cmake --build build-obhajoba -j$(nproc)
```

Použi nový priečinok `build-obhajoba`, aby neprekážala stará konfigurácia CMake z iného počítača. Potrebné sú Linux, C++20 kompilátor a CMake ≥ 3.20; pre klienta aj `nc` (Netcat). Na pomocnú ukážku nižšie používame `g++`.

## 3. Spusti server – terminál A

Stále v `sp/matching-engine`:

```bash
export MATCHING_ENGINE_ACCOUNT_ID=1001
export MATCHING_ENGINE_ACCOUNT_TOKEN=demo-token
./build-obhajoba/matching_engine_network
```

Pri úspešnom štarte počúva na `127.0.0.1:9000`. Terminál zostane obsadený serverom. Pri chybe over prihlasovacie premenné a voľný port.

## 4. Ukáž autentifikáciu – terminál B

```bash
nc 127.0.0.1 9000
```

Riadky zadávaj postupne. V tabuľkách je vždy príkaz a očakávaná odpoveď; odpoveď nepíš do klienta.

| Príkaz | Odpoveď |
|---|---|
| `NEW 1001 101 BUY 100 5` | `ERROR AUTH_REQUIRED` |
| `AUTH 1001 zly-token` | `ERROR AUTH_FAILED` |
| `AUTH 1001 demo-token` | `OK AUTHENTICATED` |

Vysvetli: konto určuje server a spojenie sa po autentifikácii naviaže na daný účet.

## 5. Ukáž pridanie, duplicitu a zrušenie

V tom istom spojení, aspoň sekundu po predchádzajúcom kroku:

| Príkaz | Odpoveď |
|---|---|
| `NEW 1002 101 BUY 100 5` | `ERROR ACCOUNT_ID_MISMATCH` |
| `NEW 1001 101 BUY 100 5` | `OK` |
| `NEW 1001 101 BUY 100 5` | `ERROR DUPLICATE_ORDER_ID` |
| `CANCEL 1001 101` | `OK` |
| `CANCEL 1001 101` | `ERROR UNKNOWN_ORDER` |

Rozlíš kontrolu účtu spojenia v `AccountRequestProxy` od kontroly vlastníctva objednávky v CoR. Pri ACCOUNT_ID_MISMATCH sa skutočná služba nezavolá a ID požiadavky sa nespotrebuje. Duplicita `order_id` cez TCP nie je ukážka idempotencie `request_id`.

## 6. Ukáž čiastočné a úplné párovanie

Počkaj aspoň sekundu a pokračuj:

| Príkaz | Odpoveď a význam |
|---|---|
| `NEW 1001 201 BUY 100 10` | `OK`; v knihe leží BUY 10 kusov. |
| `NEW 1001 202 SELL 100 4` | `OK`; obchod 4 kusy, BUY má zvyšok 6. |
| `NEW 1001 203 SELL 100 6` | `OK`; vyplní sa zvyšných 6 kusov. |
| `CANCEL 1001 201` | `ERROR UNKNOWN_ORDER`; BUY už je vyplnený. |
| `CANCEL 1001 202` | `ERROR UNKNOWN_ORDER`; prvý SELL sa tiež celý vyplnil. |

TCP neposiela zoznam obchodov, takže presné množstvá a FIFO ukáže pomocný program v kroku 9. Tento scenár používa jeden účet; prototyp umožňuje spárovanie objednávok rovnakého účtu a nemá self-trade prevention.

## 7. Ukáž rizikový limit

Počkaj aspoň sekundu:

```text
NEW 1001 301 BUY 100 1000001
```

Odpoveď: `ERROR MAX_ORDER_SIZE_EXCEEDED`. Predvolený limit jednej objednávky je 1 000 000 kusov. Pozičný limit samostatne ukáže krok 9.

## 8. Ukáž limit správ – terminál C

Nasledujúci klient pošle naraz viac príkazov než povoľuje limit spojenia. Server v termináli A musí stále bežať.

```bash
python3 - <<'PY'
import socket
with socket.create_connection(('127.0.0.1', 9000)) as s:
    s.settimeout(3)
    s.sendall(b'AUTH 1001 demo-token\n' + b'CANCEL 1001 999999\n' * 30)
    f = s.makefile('rb')
    for _ in range(31):
        print(f.readline().decode().strip())
PY
```

Uvidíš `OK AUTHENTICATED`, povolené pokusy s `ERROR UNKNOWN_ORDER` a potom `ERROR RATE_LIMIT_EXCEEDED`. Počet povolených pokusov môže závisieť od prechodu medzi časovými oknami; nejde o sľub presného poradia všetkých 31 odpovedí podľa typu chyby. AUTH tiež spotrebuje miesto v limite spojenia. Limit účtu sa zdieľa medzi jeho spojeniami.

## 9. Ukáž API jadra a funkcie, ktoré TCP nezobrazuje

Toto je samostatná demonštrácia s vlastnými procesormi, nečíta stav TCP servera. Z `sp/matching-engine` vytvor pomocný súbor mimo repozitára:

```bash
cat > /tmp/nv-obhajoba.cpp <<'CPP'
#include "orderbook/request_processor.h"
#include "orderbook/message_channel_simulator.h"
#include "orderbook/replay_log.h"
#include "orderbook/binary_protocol.h"
#include "network/token_bucket.h"
#include "network/fixed_window.h"
#include "network/metrics_rate_limiter.h"
#include "network/token_bucket_factory.h"
#include "network/gateway_config_director.h"
#include "network/bounded_queue.h"
#include <chrono>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <variant>
using namespace std::chrono_literals;
void over(bool ok, const char* text) {
    if (!ok) throw std::runtime_error(text);
    std::cout << "OK: " << text << '\n';
}
int main() {
    RequestProcessor p;
    OrderBookSubscriber replica;
    (void)replica.on_snapshot(p.snapshot());
    MessageChannelSimulator channel(
        replica, MessageChannelSimulator::DeliveryMode::Immediate);
    p.subscribe(channel);
    (void)p.process(1, NewOrder{301, Side::Sell, 100, 5, 10});
    (void)p.process(2, NewOrder{302, Side::Sell, 100, 7, 20});
    const NewOrder buy{303, Side::Buy, 110, 8, 30};
    auto result = p.process(3, buy);
    over(result.accepted && result.executions.size() == 2, "dva obchody");
    for (const auto& e : result.executions)
        std::cout << "SELL " << e.sell_order_id_ << ": "
                  << e.executed_quantity_ << " ks za " << e.execution_price_ << '\n';
    over(result.executions[0].sell_order_id_ == 301 &&
         result.executions[0].executed_quantity_ == 5 &&
         result.executions[1].sell_order_id_ == 302 &&
         result.executions[1].executed_quantity_ == 3 &&
         result.executions[0].execution_price_ == 100 &&
         result.executions[1].execution_price_ == 100, "FIFO a cena existujucej objednavky");
    auto retry = p.process(3, buy);
    over(retry.executions.size() == 2 && p.audit_log().size() == 3 &&
         p.snapshot().sequence == 3, "retry bez dalsieho vykonania a publikovania");
    over(p.process(4, CancelOrder{302, 999}).error ==
         RequestError::AccountOwnershipViolation, "ochrana vlastnictva");
    over(p.process(5, ReplaceOrder{302, NewOrder{304, Side::Sell, 105, 6, 20}}).accepted &&
         !p.order_book().contains_order(302) && p.order_book().contains_order(304), "REPLACE");
    over(replica.book().snapshot() == p.order_book().snapshot() &&
         replica.last_sequence() == p.snapshot().sequence, "Observer: replika sedi s knihou");
    p.unsubscribe(channel);

    RequestProcessor risk(RiskConfig{5, 8});
    over(risk.process(1, NewOrder{1, Side::Buy, 100, 6, 1}).error ==
         RequestError::MaxOrderSizeExceeded, "limit jednej objednavky");
    (void)risk.process(2, NewOrder{2, Side::Buy, 100, 5, 1});
    over(risk.process(3, NewOrder{3, Side::Buy, 100, 4, 1}).error ==
         RequestError::PositionLimitExceeded, "pozicny limit vratane otvorenych objednavok");

    replay_log::Recorder recorder(42);
    (void)recorder.record(1, 1, NewOrder{401, Side::Sell, 100, 2, 1});
    (void)recorder.record(2, 2, NewOrder{402, Side::Buy, 100, 2, 2});
    over(replay_log::Replayer::replay_and_validate(recorder.finish()).valid(), "deterministicky replay");
    CommandRecord record{1, 1, NewOrder{501, Side::Buy, 100, 2, 1}};
    auto bytes = std::get<binary_protocol::Bytes>(binary_protocol::encode_command(record));
    auto decoded = std::get<CommandRecord>(binary_protocol::decode_command(bytes));
    over(bytes.size() == 55 && decoded.request == record.request, "binarny kodek: NEW ma 55 bajtov");

    const auto now = IRateLimiter::Clock::now();
    TokenBucket token(2, 5.0, now);
    FixedWindow window(2, 1s, now);
    (void)token.try_consume(now); (void)token.try_consume(now);
    (void)window.try_consume(now); (void)window.try_consume(now);
    over(token.try_consume(now + 250ms) && !window.try_consume(now + 250ms),
         "Strategy: tokeny sa doplnaju, pevne okno este nepreslo");
    MetricsRateLimiter metrics(std::make_unique<FixedWindow>(1, 1s, now));
    (void)metrics.try_consume(now); (void)metrics.try_consume(now);
    over(metrics.accepted_count() == 1 && metrics.rejected_count() == 1, "Decorator: metriky 1/1");
    const GatewayConfigSettings settings{
        .connection_strategy = RateLimiterStrategy::TokenBucket,
        .account_strategy = RateLimiterStrategy::FixedWindow,
        .connection_limit = {2, 4.0, 1s},
        .account_limit = {3, 1.0, 1s},
        .credentials = {{1, "demo-token"}},
        .max_connections = 4,
        .request_queue_capacity = 16,
    };
    GatewayConfigDirector director;
    MetricsGatewayConfigBuilder metrics_builder;
    director.construct(metrics_builder, settings);
    auto config = metrics_builder.get_result();
    auto limiter = config.connection_rate_limiter_factory->create(config.per_connection_rate_limit);
    over(limiter->try_consume() && dynamic_cast<MetricsRateLimiter*>(limiter.get()),
         "Builder: konfiguracia s metrikami a Factory Method");
    PlainGatewayConfigBuilder plain_builder;
    director.construct(plain_builder, settings);
    auto plain = plain_builder.get_result();
    auto plain_limiter = plain.connection_rate_limiter_factory->create(plain.per_connection_rate_limit);
    over(dynamic_cast<TokenBucket*>(plain_limiter.get()) != nullptr,
         "Builder: rovnaky Director zostavi konfiguraciu bez metrik");
    BoundedQueue<int> queue(1);
    over(queue.try_push(1) && !queue.try_push(2), "ohranicena fronta odmietne dalsiu polozku");
}
CPP
g++ -std=c++20 -pthread -I src /tmp/nv-obhajoba.cpp \
    src/orderbook/binary_protocol.cpp -o /tmp/nv-obhajoba
/tmp/nv-obhajoba
```

Všetky overenia majú vypísať `OK:`. Obchody budú **SELL 301: 5 ks za 100** a **SELL 302: 3 ks za 100**. Pri neúspechu sa program ukončí chybou; netvár sa, že ukážka prešla. Ukážka fronty dokazuje kapacitné správanie kontajnera, nie vyvolanie `SERVER_BUSY` na bežiacom TCP serveri.

## 10. Ukáž vzory v zdrojovom kóde

Otvor [prehľad na obhajobu](OBHAJOBA_PREHLAD.md) a postupne ukáž:

1. `tcp_gateway_main.cpp`, `gateway_config_director.h`, `gateway_config_builder.h`: Director, spoločné rozhranie a dva konkrétne buildery. Ukáž rozdiel konfigurácie bez metrík a s metrikami, `get_result()` a vytvorenie aplikácie.
2. `rate_limiter_factory.h` + konkrétne factories: virtuálne `create()`.
3. `rate_limiter.h`, `token_bucket.h`, `fixed_window.h`: spoločné rozhranie a dva algoritmy.
4. `metrics_rate_limiter.h`: delegovanie a pridané počítadlá.
5. `request_processor.h`: Command triedy, výber príkazu, cache a audit. Priznaj slabé polymorfné využitie Commandu.
6. `request_validation.h`: `next_`, `handle()` a zastavenie pri prvej chybe.
7. `order_book_publisher.h` a `matching_engine_application.cpp`: registrácia Observera, publikovanie a inicializácia repliky.
8. `account_request_proxy.h` a `request_submission_service.h`: spoločné `submit()`, odmietnutie cudzieho účtu pred delegovaním a pridelenie ID až pri úspešnom vložení. V `process_line()` ukáž vytvorenie Proxy po AUTH a volanie cez rozhranie. Breakpoint na delegovaní sa pri ACCOUNT_ID_MISMATCH nedosiahne.

Ak chceš ukázať prepnutie stratégie v serveri, zastav ho, v `tcp_gateway_main.cpp` prepni priradenia `connection_strategy` a/alebo `account_strategy` na Token Bucket a znova zostav aplikáciu. Ponechaj jedno aktívne priradenie pre spojenie a jedno pre účet. Zmenu konkrétneho buildera ukáže prepnutie medzi `MetricsGatewayConfigBuilder` a `PlainGatewayConfigBuilder` pri nezmenenom Directore. Po ukážke môžeš výber vrátiť. Rozdiel algoritmov je spoľahlivo viditeľný už v kroku 9 bez úpravy zdrojov.

## 11. Voliteľne ukáž samostatný parser

Z `sp/matching-engine`:

```bash
printf 'NEW 1001 901 BUY 100 5\nCANCEL 1001 901\nNEZNAMY\n' \
    | ./build-obhajoba/matching_engine_demo
```

Výpis obsahuje `VALID NEW ORDER`, `VALID CANCEL COMMAND` a odmietnutie neznámeho príkazu. Tento program nemá knihu a obchody nevykonáva; AUTH v ňom nie je.

## 12. Ukončenie a záverečné vysvetlenie

Klienta ukonči Ctrl+C v termináli B a server Ctrl+C v A. Tým sa proces ukončí a jeho stav zanikne. Nie je to demonštrácia riadneho `stop()` s vyprázdnením fronty: na to treba volať metódu z iného vlákna a počkať na návrat `run()`.

Na záver pripomeň obmedzenia: lokálne TCP bez TLS, stav v pamäti, jeden worker, chýbajúce trvalé úložisko a rast auditu/cache. Demonštrácia ukazuje funkčné jadro a návrhové vzory, nie produkčnú burzu.
