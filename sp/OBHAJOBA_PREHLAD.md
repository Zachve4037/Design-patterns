# Čo vedieť na obhajobu

## Projekt za 30 sekúnd

Matching Engine je demonštračné jadro burzy v C++20. Prijíma limitné nákupné a predajné objednávky, validuje ich a páruje podľa priority ceny a poradia prijatia. TCP brána rieši komunikáciu, autentifikáciu a limity správ. Jeden worker postupne mení knihu a procesor oznamuje jej zmeny pozorovateľom. Dáta sú v pamäti.

## Tok jednej požiadavky

`TCP riadok → limit spojenia → autentifikácia → limit účtu → parser → AccountRequestProxy → WorkerRequestSubmissionService → ohraničená FIFO fronta → worker → RequestProcessor → Command → validačný reťazec → OrderBook → audit/cache → Observer → výsledková fronta → TCP odpoveď`.

Pri úvodnom AUTH sa ešte neuplatňuje limit účtu. Chyby brány sa do auditu procesora nedostanú. Pri zamietnutí validáciou sa kniha nemení; zamietnutie sa však pri požiadavke v správnom poradí zaznamená. Opakovanie už spracovaného ID vracia cache a nevykoná operáciu ani publikovanie znovu.

## Kniha a párovanie

- BUY ceny sú zoradené zostupne, SELL vzostupne (`std::map`). Na jednej cene platí FIFO (`std::list`).
- BUY sa páruje, ak jeho cena dosahuje najlepšiu SELL cenu; pri SELL opačne.
- Obchod prebehne za cenu objednávky, ktorá už leží v knihe. Množstvo je minimum zostávajúcich množstiev.
- Nevyplnený zvyšok zostáva v knihe. Vyplnené objednávky sa z nej odstránia.
- `order_index_` umožňuje vyhľadať objednávku podľa ID bez prechádzania celej knihy.
- REPLACE vyžaduje nové, voľné ID. Pôvodnú objednávku nahradí novou s novou časovou prioritou; najprv prebehne validácia.
- Rizikové kontroly sledujú veľkosť objednávky a najhoršiu dlhú/krátku expozíciu: realizovanú pozíciu aj otvorené objednávky rovnakej strany.

## Identifikátory a poradie

| Pojem | Význam |
|---|---|
| `account_id` | Účet; musí súhlasiť s autentifikovaným TCP spojením. |
| `order_id` | Objednávka; musí byť jedinečná medzi aktuálne otvorenými objednávkami. |
| `request_id` | Konkrétna požiadavka; procesor podľa neho rozpoznáva opakovanie. TCP ho prideľuje automaticky. |
| `command_sequence` | Poradie spracovania príkazov; spotrebuje ho aj obchodné zamietnutie v správnom poradí. |
| Sekvencia objednávky | Poradie prijatia do jadra; pri rovnakej cene procesor zabezpečuje FIFO vložením na koniec zoznamu. |
| Sekvencia delty | Poradie publikovaných zmien knihy; odberateľ podľa nej odhalí chýbajúcu alebo starú správu. |

## Osem vzorov: kde sú a ako ich vysvetliť

| Vzor | Konkrétne použitie | Čo povedať pri obhajobe |
|---|---|---|
| Builder | `IGatewayConfigBuilder`, `GatewayConfigDirector`, `PlainGatewayConfigBuilder`, `MetricsGatewayConfigBuilder` → `GatewayConfig` | Director určuje spoločný postup konštrukcie. Konkrétne buildery zostavia factory bez metrík alebo s metrikami. `get_result()` odovzdá iba kompletný produkt a resetuje builder. Voľba stratégie spojenia a účtu je nezávislá. |
| Factory Method | `IRateLimiterFactory::create()`, `TokenBucketFactory`, `FixedWindowFactory` | Prepisovaná výrobná metóda rozhoduje, ktorý limiter vznikne. Brána používa factory cez rozhranie. Je to minimalistická podoba vzoru. |
| Strategy | `IRateLimiter`, `TokenBucket`, `FixedWindow` | Brána deleguje rozhodnutie na zameniteľný algoritmus. Výber komentovaním v `main` a opätovné zostavenie neznamená živé prepínanie počas behu. |
| Decorator | `MetricsRateLimiter` | Má rovnaké rozhranie ako obalený limiter, deleguje rozhodnutie a pridáva počítadlá. Server ich zatiaľ nevypisuje. |
| Command | `ICommand`, `NewOrderCommand`, `CancelOrderCommand`, `ReplaceOrderCommand` | Objekt zapuzdruje údaje operácie a deleguje vykonanie na receiver. Najslabšie využitý vzor: procesor stále rozlišuje varianty a konkrétny príkaz hneď vykoná; spoločné rozhranie nevyužíva polymorfne. |
| Observer | `OrderBookPublisher` → `IOrderBookObserver` → `MessageChannelSimulator` | Publisher pozná rozhranie pozorovateľov. Aplikácia registruje kanál, ktorý doručuje delty do `OrderBookSubscriber`. Kanál je skutočný Observer; subscriber udržiava repliku. |
| Chain of Responsibility | `IRequestValidationHandler` a päť handlerov | Úspešná kontrola pokračuje ďalším handlerom; prvá chyba zastaví validáciu. Je to validačný variant CoR. |
| Proxy | `IRequestSubmissionService`, `AccountRequestProxy`, `WorkerRequestSubmissionService` | Proxy a skutočná služba majú rovnaké rozhranie. Proxy pri inom účte zamietne príkaz bez delegovania a spotreby ID. Pri zhode ho odovzdá službe na zaradenie do fronty. |

Poradie validácie: **Basic → OrderState → MaxOrderSize → OrderUniqueness → PositionLimit**. OrderState kontroluje existenciu a vlastníctvo pri CANCEL/REPLACE.

Strategy vyberá **správanie existujúcej služby**; Factory Method rieši **vytvorenie služby**. Decorator pridáva metriky, Proxy kontroluje prístup. `MatchingEngineApplication` vlastní a prepája komponenty; nevykazujeme ju ako samostatný vzor. Proxy overuje účet relácie, CoR vlastníctvo konkrétnej objednávky.

## Prevádzka a obmedzenia

- Linux, C++20, CMake ≥ 3.20. `poll()` obsluhuje sockety; `eventfd` budí bránu pri výsledkoch workeru.
- Predvolene spúšťaný server: `127.0.0.1:9000`, Fixed Window 10 správ/spojenie a 50 správ/účet za jednosekundové okno. AUTH spotrebuje limit spojenia.
- Alternatívny Token Bucket: kapacity 10/50, dopĺňanie 5/20 tokenov za sekundu. Umožňuje úvodný nápor a postupné dopĺňanie.
- Jeden worker zabezpečuje jedno poradie zmien. Viac workerov nad rovnakým procesorom by vyžadovalo ďalší návrh synchronizácie alebo rozdelenie stavu.
- Plná vstupná fronta vracia `ERROR SERVER_BUSY`; brána nečaká na miesto. Worker môže čakať na miesto vo výsledkovej fronte.
- TCP podporuje `AUTH`, `NEW`, `CANCEL`. REPLACE je v API jadra a binárnom kodeku. Binárny kodek nie je samostatný TCP server.
- `matching_engine_demo` iba parsuje a validuje vstup; nevykonáva obchody.
- TCP vracia `OK` alebo `ERROR`, neposiela klientovi podrobnosti obchodov ani celú knihu.
- Replika sa v aplikácii aktualizuje synchrónne v pracovnom vlákne. Registrácia pozorovateľov a čítanie snapshotov nesmú súbežne pretekať so spracovaním.
- Determinizmus znamená rovnaký výsledok pre rovnaké zoradené vstupy, úvodný stav a rizikové limity. Sieťové poradie a časové rate limity túto vlastnosť samy negarantujú.
- Replay zaznamenáva údaje príkazov, rekonštruuje stav a overuje kontrolné súčty vrátane rizikovej konfigurácie. Nie je to trvalé úložisko na disku.
- Chýbajú TLS, trvalá história, obnova po reštarte a obmedzenie rastu auditu/cache. Reštart vymaže knihu aj stav účtov v pamäti.
- Server nemá obsluhu SIGINT pre riadne volanie `stop()`; Ctrl+C ukončuje proces. Implementované riadne zastavenie vyžaduje zavolať `stop()` a počkať na návrat `run()`.

## Čo netvrdiť

Nemáme Strategy pre rôzne algoritmy párovania, Abstract Factory, undo ani frontu polymorfných `ICommand`. Fronta aj replay pracujú s dátovým `ClientRequest`. Netvrdiť, že metriky už poskytujú monitoring alebo že prototyp je produkčná burza.

## Kde sa rýchlo orientovať v kóde

- [Spustenie, konfigurácia a výber stratégií](matching-engine/src/tcp_gateway_main.cpp)
- [Zostavenie aplikácie a registrácia Observera](matching-engine/src/network/matching_engine_application.cpp)
- [Proxy](matching-engine/src/network/account_request_proxy.h), [rozhranie a skutočná služba](matching-engine/src/network/request_submission_service.h)
- [Spracovanie, Command, cache, audit a rizikový stav](matching-engine/src/orderbook/request_processor.h)
- [Validačný reťazec](matching-engine/src/orderbook/request_validation.h)
- [Kniha a párovanie](matching-engine/src/orderbook/order_book.h)
- [Publisher](matching-engine/src/orderbook/order_book_publisher.h), [kanál](matching-engine/src/orderbook/message_channel_simulator.h), [replika](matching-engine/src/orderbook/order_book_subscriber.h)
- [Replay](matching-engine/src/orderbook/replay_log.h), [binárny kodek](matching-engine/src/orderbook/binary_protocol.cpp)
