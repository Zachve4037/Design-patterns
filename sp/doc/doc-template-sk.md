---
papersize: a4
header-includes:
  - \usepackage[slovak,shorthands=off]{babel}
  - \usepackage[sk]{datetime2}
  - \usepackage{fancyhdr}
  - \usepackage{float}
  - \usepackage[T1]{fontenc}
  - \usepackage[includehead,headheight=44pt,top=1.5cm,left=2.5cm,bottom=2.5cm,right=2.5cm,headsep=0.5cm]{geometry}
  - \usepackage{graphicx}
  - \usepackage{inconsolata}
  - \usepackage[utf8]{inputenc}
  - \usepackage{sectsty}
  - \usepackage{setspace}
  - \usepackage{xcolor}
  - \usepackage{fvextra}
  - \usepackage{seqsplit}
  - \DefineVerbatimEnvironment{Highlighting}{Verbatim}{commandchars=\\\{\},breaklines,breakanywhere,fontsize=\small}
  - \floatplacement{figure}{H}
  - \captionsetup[figure]{font=small,labelfont=bf}
  - \setstretch{1.2}
  - \pagestyle{fancy}
  - \fancyhf{}
  - \fancyhead[L]{6II0025 Návrhové vzory}
  - \fancyhead[R]{\includegraphics[height=40pt]{img/doc-header-img.jpg}}
  - \fancyfoot[C]{\thepage}
  - \definecolor{DarkBlue}{RGB}{0,45,114}
  - \sectionfont{\color{DarkBlue}\rmfamily}
  - \subsectionfont{\color{DarkBlue}\rmfamily}
  - \subsubsectionfont{\color{DarkBlue}\rmfamily}
  - \renewcommand{\familydefault}{\sfdefault}
  - \renewcommand{\ttdefault}{zi4}
---


\begin{titlepage}
\centering
\begin{figure}[H]
\centering
\includegraphics[width=0.5\textwidth]{img/doc-title.jpg}
\end{figure}
\bigskip
{\LARGE Návrhové vzory \\}
{\large Semestrálna práca \\}
\bigskip
{\large Matej Zachveja \\}
\end{titlepage}



\clearpage

\tableofcontents

\clearpage



\clearpage



# Popis problému
Na semestrálnu prácu som zvolil svoj vlastný projekt jednoduchého Matching Enginu.
Ide o systém, ktorý simuluje fungovanie burzy, konkrétne prijíma nákupné a predajné objednávky, uchováva ich v knihe objednávok a páruje ich podľa zvolených pravidiel, ako napríklad ceny a času prijatia.
Projekt mám už rozpracovaný, avšak ešte určite nie dokončený. Projekt mi mimo štúdia C++ slúži aj na rozšírenie obzorov v oblastí návrhu a architektúry a aj preto mi to príde ako vhodný kandidát pre túto semestrálnu prácu.
V aktuálnej implementácii sú použité tieto návrhové vzory:

* Builder - postupné vytváranie a validácia konfigurácie sieťovej brány.
* Factory Method - vytváranie konkrétnych implementácií obmedzovačov požiadaviek.
* Command - zapuzdrenie pridania, zrušenia a nahradenia objednávky.
* Strategy - výber algoritmu obmedzovania požiadaviek.
* Observer - distribúcia zmien knihy objednávok do repliky.
* Chain of Responsibility - postupná validácia obchodných požiadaviek.
* Facade - zostavenie komponentov, spustenie a zastavenie systému.
* Decorator - doplnenie metrík prijatých a zamietnutých požiadaviek k limiteru.

Cieľom ale nie je dokončiť celý obchodný systém, ale vhodne navrhnúť funkčné jadro v ktorom budu tieto návrhové vzory zmysluplne implementované.

\clearpage
# Univerzálny návrh
Aplikácia Matching Engine je rozdelená na dve hlavné časti – jadro systému a sieťovú vrstvu. Jednotlivé časti majú oddelené zodpovednosti a spolupracujú prostredníctvom definovaných rozhraní.

Jadro systému zabezpečuje správu knihy objednávok a spracovanie obchodných požiadaviek. Hlavnými komponentmi sú `OrderBook`, ktorý uchováva a páruje objednávky, a `RequestProcessor`, ktorý zabezpečuje ich spracovanie a validáciu.

Sieťová vrstva zabezpečuje komunikáciu s klientmi prostredníctvom TCP spojenia. Prijaté požiadavky odovzdáva na spracovanie a zabezpečuje autentifikáciu, obmedzovanie počtu požiadaviek a odosielanie odpovedí.

Pri spracovaní požiadavky `RequestProcessor` vyberie príslušný príkaz implementujúci `ICommand`. Príkaz deleguje vykonanie späť na príslušnú metódu procesora, ktorá spustí validačný reťazec a pri úspechu zmení knihu objednávok `OrderBook`.

Jednotlivé komponenty vlastní a prepája trieda `MatchingEngineApplication`. Inicializuje repliku knihy objednávok, registruje `MessageChannelSimulator` ako pozorovateľa a zabezpečuje spustenie a zastavenie aplikácie. Vstup do fronty chráni `AccountRequestProxy`, ktorý overí účet a až potom deleguje požiadavku na službu `WorkerRequestSubmissionService`.

Vzťahy medzi triedami sú zachytené v diagramoch pri jednotlivých návrhových vzoroch. Sekvenčný diagram v časti o spracovaní požiadaviek opisuje spoluprácu sieťovej vrstvy, jadra a pozorovateľov.

\clearpage
# Popis kandidátov a aktuálneho stavu pôvodnej podoby projektu
| Kandidát| Aktuálny stav| Záver|
| -------- | ------- | ------- |
| Command| `ClientRequest` je `std::variant` a `RequestProcessor::execute()` rozhoduje pomocou `std::get_if`.   | Zatiaľ nie je plnohodnotný GoF Command.|
| Strategy| `TcpGateway` používa priamo `TokenBucket`.    | Zatiaľ nie je Strategy, chýba spoločné rozhranie a vymeniteľné algoritmy.|
| Observer| `Publisher` vytvára delty, Subscriber ich prijíma.    | Zatiaľ nie je klasický Observer, publisher nemá registrovaných pozorovateľov ani ich neupozorňuje.|
| Builder| `GatewayConfig` a `RiskConfig` sú konfiguračné štruktúry.   | Builder sa nepoužíva.|
| Factory Method | Konfigurácia sa odovzdáva priamo konštruktorom a konkrétne implementácie sa vytvárajú priamo.    | Factory Method sa zatiaľ nepoužíva.|
| Facade| `RequestProcessor` poskytuje jednotné rozhranie pre požiadavky.    | Má niektoré podobné vlastnosti, ale jeho hlavnou úlohou je spracovanie doménových požiadaviek.|
| Decorator| Nie je tu spoločné rozhranie pre dekorovateľné služby, napr. `IEventSink`.    | Zatiaľ sa nepoužíva.|
| Chain of Responsibility | Validácia požiadaviek je vykonávaná priamo v triede `RequestProcessor`.| Zatiaľ sa nepoužíva, pretože jednotlivé validačné kroky nie sú oddelené do samostatných handlerov.|

\clearpage
# Návrhové vzory
V semestrálnej práci sú použité nasledujúce návrhové vzory:

* kreačné: Builder a Factory Method,
* behaviorálne: Command, Strategy, Observer a Chain of Responsibility,
* štrukturálne: Proxy a Decorator.

## Kreačné
### Builder
Vhodný na vytváranie konfigurácie sieťovej brány `GatewayConfig`, ktorá obsahuje viacero nastavení,
napríklad obmedzenia požiadaviek, prihlasovacie údaje a kapacitu fronty. Umožňuje 
zostaviť konfiguráciu postupne a prehľadne bez potreby rozsiahleho konštruktora s veľkým počtom parametrov.

Alternatívou by bolo vytváranie konfigurácie priamo pomocou konštruktora alebo jej ručné nastavovanie. Pri 
väčšom počte voliteľných nastavení by však takýto prístup znižoval čitateľnosť kódu.
Samostatná vytváracia funkcia by navyše neoddeľovala opakovateľný postup konštrukcie od jeho
konkrétnej realizácie.
Abstract Factory by v tomto prípade nebola vhodná, pretože nepotrebujeme vytvárať celé rodiny 
súvisiacich objektov, ale jednu konfiguračnú štruktúru.

![Builder - konfigurácia sieťovej brány](img/builder.png){ width=100% height=130mm }

\clearpage
### Factory Method
Používam ju na vytváranie konkrétnych implementácií obmedzovačov požiadaviek `IRateLimiter`, napríklad 
`TokenBucket` a `FixedWindow`. Vďaka tomu nemusí sieťová brána poznať detaily vytvárania jednotlivých 
implementácií a môže pracovať so spoločným rozhraním.

Alternatívou by bolo vytváranie objektov priamo pomocou `std::make_unique` alebo použitie podmienok na výber konkrétnej triedy. Factory Method oddeľuje vytváranie objektov od ich používania. Abstract Factory nebola zvolená, pretože projekt nepotrebuje vytvárať celé rodiny súvisiacich objektov, ale jednotlivé implementácie jedného typu služby.

![Factory Method - vytváranie obmedzovačov](img/factory_method.png){ width=100% }

\clearpage
## Behaviorálne
### Command
Použitý na zapuzdrenie operácií nad knihou objednávok, konkrétne `NEW`, `CANCEL` a `REPLACE`. Každá operácia má vlastnú triedu, ktorá reprezentuje požiadavku a zabezpečuje jej vykonanie.

Alternatívou by bolo ponechať spracovanie všetkých operácií v jednej metóde pomocou podmienok alebo prepínača. Pri väčšom počte operácií by však takýto prístup viedol k rozsiahlej a menej prehľadnej metóde. Command umožňuje jednotlivé operácie oddeliť a jednoduchšie rozširovať. Ďalšou možnosťou by bol Interpreter, ten je však vhodnejší na vyhodnocovanie výrazov alebo gramatiky jazyka, zatiaľ čo naše príkazy predstavujú samostatné operácie.

![Command - príkazy a ich vykonanie procesorom](img/command.png){ width=100% }

\clearpage
### Strategy
Využitie pri výbere algoritmu na obmedzovanie požiadaviek prostredníctvom spoločného rozhrania `IRateLimiter`. Projekt využíva implementácie `TokenBucket` a `FixedWindow`, medzi ktorými je možné vyberať podľa konfigurácie.

V súbore `tcp_gateway_main.cpp` sa výber vykonáva zakomentovaním a odkomentovaním príslušných blokov s `TokenBucketFactory` alebo `FixedWindowFactory`, samostatne pre spojenie a účet. Po zmene je potrebné aplikáciu znova zostaviť. V odovzdávanej verzii sú aktívne bloky pre `FixedWindowFactory` obalené dekorátorovou factory pre metriky.

Alternatívou by bolo implementovať všetky algoritmy priamo v sieťovej bráne a vyberať ich pomocou podmienok. Takéto riešenie by však prepájalo logiku sieťovej komunikácie s konkrétnymi algoritmami. Strategy ich oddeľuje a umožňuje ich jednoduchú výmenu bez úprav hlavnej logiky brány. Ďalšou možnosťou by bol Template Method, ktorý však definuje spoločný postup algoritmu a umožňuje meniť jeho jednotlivé kroky. V našom prípade potrebujeme vymieňať celé algoritmy. State by takisto nebol vhodný, pretože výber algoritmu nezávisí od vnútorného stavu objektu.

![Strategy - vymeniteľné algoritmy obmedzovania](img/strategy.png){ width=100% }

\clearpage
### Observer
Observer je vhodný na oznamovanie zmien v knihe objednávok. `RequestProcessor` obsahuje `OrderBookPublisher`, ktorý odkazuje na tú istú knihu ako procesor. Po úspešnej požiadavke vytvorí deltu a informuje zaregistrovaných pozorovateľov. `MatchingEngineApplication` registruje `MessageChannelSimulator`, ktorý doručuje delty do `OrderBookSubscriber` a tým aktualizuje repliku knihy aj pri spracovaní požiadaviek cez TCP.

Alternatívou by bolo priame prepojenie publishera s konkrétnym subscriberom. Takéto riešenie by však vytváralo pevné závislosti a sťažovalo pridávanie ďalších príjemcov zmien. Ďalšou možnosťou by bol Mediator, ktorý však slúži predovšetkým na koordináciu komunikácie medzi viacerými objektmi. V našom prípade potrebujeme najmä oznamovať zmeny všetkým zaregistrovaným pozorovateľom.

\clearpage
![Observer - publikovanie zmien a aktualizácia repliky](img/observer.png){ width=100% height=210mm }

\clearpage
### Chain of Responsibility
Chain of Responsibility je vhodný na postupnú validáciu požiadaviek. Jednotlivé kontroly sú rozdelené do samostatných handlerov, napríklad kontroly základných parametrov, stavu objednávky, maximálnej veľkosti a pozičných limitov. Požiadavka postupuje reťazcom handlerov, kým neprejde všetkými kontrolami alebo nie je zamietnutá.

Konkrétne poradie je `BasicValidationHandler`, `OrderStateValidationHandler`, `MaxOrderSizeValidationHandler`, `OrderUniquenessValidationHandler` a `PositionLimitValidationHandler`. Metóda `handle()` vracia prvú chybu ako `optional<RequestError>`; pri úspechu vráti `std::nullopt`.

Alternatívou by bolo vykonávať všetky kontroly priamo v `RequestProcessor` pomocou podmienok. Pri väčšom počte validačných pravidiel by však táto trieda postupne preberala príliš veľa zodpovednosti. Ďalšou možnosťou by bol Specification, ktorý umožňuje skladať validačné pravidlá a podmienky. Chain of Responsibility je vhodnejší, pretože potrebujeme jednotlivé kontroly vykonávať postupne a umožniť handleru ukončiť spracovanie požiadavky.

![Chain of Responsibility - validačný reťazec](img/chain_of_responsibility.png){ width=100% }


\clearpage
## Štrukturálne
### Proxy

`AccountRequestProxy` je ochranný zástupca služby odovzdania požiadavky do fronty. Spolu so skutočnou službou `WorkerRequestSubmissionService` implementuje `IRequestSubmissionService`. Po úspešnom AUTH vznikne pre reláciu Proxy s overeným účtom; brána ho používa cez spoločné rozhranie.

Proxy porovná účet príkazu s účtom relácie. Pri nezhode vráti `AccountIdMismatch` bez volania služby, pridelenia ID alebo zmeny knihy. Pri zhode deleguje požiadavku. Skutočná služba overí dostupnosť workera a rozsah ID, neblokujúco vloží príkaz do fronty a až po úspechu zvýši ID. Stav `Queued` znamená zaradenie; konečná TCP odpoveď príde až po spracovaní workerom.

Alternatívou je pôvodná kontrola priamo v bráne. Proxy ju samostatne zapuzdruje. Adapter by menil rozhranie, Decorator pridáva metriky. Kontrola vlastníctva konkrétnej objednávky zostáva vo validačnom reťazci.

![Proxy - ochrana vstupu do fronty](img/proxy.png){ width=100% height=155mm }

\clearpage
### Decorator
Umožňuje rozšíriť existujúce rate limitery o meranie metrík bez potreby meniť ich pôvodnú implementáciu. `MetricsRateLimiter` obaluje objekt implementujúci `IRateLimiter` a zaznamenáva počet prijatých a zamietnutých požiadaviek, pričom zachováva pôvodné rozhranie.

Alternatívou by bolo doplniť meranie priamo do tried `TokenBucket` a `FixedWindow`. Tým by sa však miešala logika obmedzovania požiadaviek s logikou merania. Decorator tieto zodpovednosti oddeľuje a umožňuje pridať metriky k rôznym implementáciám rovnakým spôsobom. Ďalšou možnosťou by bol Proxy, ktorý však slúži predovšetkým na sprostredkovanie alebo kontrolu prístupu k objektu, zatiaľ čo Decorator rozširuje jeho funkcionalitu o dodatočné správanie.

![Decorator - metriky obmedzovača požiadaviek](img/decorator.png){ width=100% }


\clearpage
# Implementácia
## Výber programovacieho jazyka
Projekt je implementovaný v C++20, ktorý bol použitý aj v jeho pôvodnej podobe. Umožňuje pracovať s explicitným vlastníctvom objektov, štandardnými kontajnermi, polymorfizmom a vláknami potrebnými pre jadro a sieťovú vrstvu.

## Knižnice tretích strán
V aktuálnej podobe projekt nevyužíva externé C++ knižnice. Implementácia využíva štandardnú knižnicu C++20 a systémové rozhrania operačného systému Linux.
Na podporu práce s vláknami sa v CMake používa `find_package(Threads REQUIRED)` a následné prepojenie pomocou `Threads::Threads`. Projekt používa napríklad `std::thread`, synchronizačné primitíva a atomické premenné zo štandardnej knižnice C++.
Projekt sa vyvíjal s testami, tie však spolu s benchmarkmi nie sú súčasťou odovzdávanej verzie. Na jej zostavenie nie sú potrebné externé C++ knižnice.


## Implementačné detaily
### Architektúra projektu
Zdrojový kód projektu je rozdelený do dvoch hlavných priečinkov:
- `src/orderbook` – obsahuje jadro systému, teda knihu objednávok, spracovanie požiadaviek, validačné mechanizmy a súvisiace triedy.
- `src/network` – obsahuje sieťovú komunikáciu, pracovné vlákno, konfiguráciu sieťovej brány a implementácie obmedzovania požiadaviek.

Vstupný bod `main.cpp` slúži na spustenie demonštračnej aplikácie `matching_engine_demo`. Hlavná sieťová aplikácia využíva `tcp_gateway_main.cpp` a spúšťa sa ako `matching_engine_network`.

### Kniha objednávok
Kniha objednávok je implementovaná v triede `OrderBook`. Uchováva nákupné a predajné objednávky oddelene. Nákupné objednávky sú uložené v kontajneri `std::map` zoradenom zostupne podľa ceny, zatiaľ čo predajné objednávky sú zoradené vzostupne. Vďaka tomu je možné jednoducho získať najlepšiu nákupnú a predajnú cenu.
Na každej cenovej úrovni (`PriceLevel`) sa nachádza zoznam objednávok typu `std::list`. Objednávky na rovnakej cenovej úrovni sa spracujú v poradí, v akom boli prijaté. Tým sa zabezpečuje princíp priority ceny a času (`Price-Time Priority`).
Pre rýchle vyhľadávanie objednávok podľa ich identifikátora sa používa pomocná hashovacia tabuľka `order_index_`. Tá uchováva informáciu o cenovej úrovni a pozícii objednávky v zozname. Vďaka tomu nie je pri rušení objednávky potrebné prehľadávať celú knihu.
Pri prijatí novej objednávky sa systém pokúsi nájsť objednávky na opačnej strane knihy, s ktorými je možné vykonať obchod. K párovaniu dôjde vtedy, keď sa nákupná cena rovná alebo prevyšuje predajnú cenu, prípadne keď je predajná cena rovná alebo nižšia ako nákupná cena. Obchod sa vykonáva za cenu existujúcej objednávky v knihe. Ak sa objednávku nepodarí úplne vyplniť, jej zostávajúca časť sa uloží do knihy objednávok.
Kniha podporuje základné operácie pridania, zrušenia a nahradenia objednávky. Pri vykonaní obchodu vzniká `ExecutionEvent`, ktorý obsahuje informácie o realizovanom obchode vrátane identifikátorov objednávok, účtov, ceny a množstva.

\clearpage
### Spracovanie požiadaviek
Spracovanie požiadaviek zabezpečuje trieda `RequestProcessor`. Podporuje tri základné typy operácií:
* vytvorenie novej objednávky (NEW)
* zrušenie objednávky (CANCEL)
* nahradenie existujúcej objednávky (REPLACE)

Jednotlivé operácie sú reprezentované samostatnými príkazmi, ktoré zapuzdrujú údaje potrebné na ich vykonanie.
Pred vykonaním požiadavky sa kontroluje jej platnosť. Validácia je rozdelená do samostatných krokov, ktoré kontrolujú napríklad správnosť údajov, vlastníctvo objednávky a dodržanie nastavených limitov. Ak niektorá kontrola zlyhá, požiadavka sa zamietne a ďalšie spracovanie nepokračuje.
`RequestProcessor` eviduje identifikátory spracovaných požiadaviek. Pri opakovaní rovnakého `request_id` a obsahu vráti pôvodný výsledok bez ďalšieho vykonania, auditu a publikovania zmien. Pri zmene obsahu rovnaké ID odmietne. Táto idempotencia patrí API procesora: TCP klient vlastné `request_id` neposiela a brána každej zaradenej požiadavke pridelí nové ID. Opätovné odoslanie textového príkazu preto predstavuje novú požiadavku.
Požiadavky prijaté cez sieťovú vrstvu sa ukladajú do ohraničenej fronty, ktorú spravuje `MatchingWorker`. Samostatné pracovné vlákno následne odoberá požiadavky z fronty a odovzdáva ich na spracovanie. Hoci sieťová vrstva dokáže obsluhovať viacero spojení, samotné operácie nad knihou objednávok sa vykonávajú postupne. Tým sa zabezpečuje konzistentný stav knihy a zachováva sa poradie spracovania požiadaviek.
Ohraničená fronta obmedzuje pamäť čakajúcich požiadaviek. Ak je plná, brána nečaká na uvoľnenie miesta: novú požiadavku nezaradí a klientovi odpovie `ERROR SERVER_BUSY`. Klient ju môže skúsiť odoslať neskôr. História, audit a cache výsledkov v procesore sú samostatné pamäťové štruktúry, ktoré počas behu rastú a nemajú implementovanú retenciu.

Nasledujúce tri časti sekvenčného diagramu zachytávajú prijatie TCP požiadavky, vykonanie operácie v jadre a následné publikovanie zmeny do repliky.

Odpovede zachovávajú poradie požiadaviek klienta. Ani okamžité zamietnutie `SERVER_BUSY` nepredbehne odpoveď na skoršiu požiadavku, ktorá sa ešte spracúva.

\clearpage
![Sekvenčný diagram - TCP brána a pracovné vlákno](img/Sequence-diagram.png){ width=100% height=210mm }

\clearpage
![Sekvenčný diagram - Proxy a prijatie do fronty](img/Sequence-submission.png){ width=100% height=210mm }

\clearpage
![Sekvenčný diagram - vykonanie požiadavky v jadre](img/Sequence-processing.png){ width=100% height=205mm }

\clearpage
![Sekvenčný diagram - publikovanie zmien a aktualizácia repliky](img/Sequence-observer.png){ width=100% height=205mm }

\clearpage

### Sieťová komunikácia
Sieťovú komunikáciu zabezpečuje trieda `TcpGateway`, ktorá vytvára TCP server a prijíma spojenia od klientov. Komunikácia prebieha pomocou textových príkazov `AUTH`, `NEW` a `CANCEL`. Prijaté údaje sa spracujú a následne sa vytvorí odpoveď pre klienta.
Server využíva neblokujúce sockety a systémové volanie `poll()`, pomocou ktorého sleduje aktivitu na viacerých spojeniach. Vďaka tomu nemusí čakať na dáta od jedného klienta a môže priebežne obsluhovať aj ostatné spojenia.
Po spracovaní požiadavky sieťová brána odošle príslušnému klientovi odpoveď.
Systém obmedzuje maximálny počet súčasných spojení a veľkosť odchádzajúcich dát. Pri odosielaní odpovedí zohľadňuje aj stav socketu, aby sa predišlo blokovaniu pri pomalých klientoch. Ak klient nedokáže prijímať dáta dostatočne rýchlo, množstvo čakajúcich dát je obmedzené nastavenou kapacitou.

### Obmedzovanie požiadaviek
Na obmedzovanie počtu požiadaviek slúži rozhranie `IRateLimiter`, ktoré umožňuje používať rôzne algoritmy obmedzovania bez zmeny sieťovej vrstvy. Projekt obsahuje dve implementácie: `TokenBucket` a `FixedWindow`.
Algoritmus `TokenBucket` využíva zásobník tokenov, ktoré sa postupne dopĺňajú podľa nastavenej rýchlosti. Každá požiadavka spotrebuje určitý počet tokenov. Ak ich nie je dostatok, požiadavka je zamietnutá. Tento algoritmus umožňuje krátkodobé zvýšenie intenzity požiadaviek, pokiaľ sú v zásobníku dostupné tokeny.
`FixedWindow` rozdeľuje čas na pevne stanovené intervaly a počíta počet požiadaviek v každom intervale. Po dosiahnutí nastaveného limitu ďalšie požiadavky v danom intervale zamieta. Na začiatku nového intervalu sa počítadlo vynuluje.
Systém používa dva druhy limitov. Limit pre TCP spojenie obmedzuje počet požiadaviek prichádzajúcich z konkrétneho spojenia, zatiaľ čo limit pre používateľský účet sleduje požiadavky daného účtu bez ohľadu na to, cez ktoré spojenie boli odoslané. Vďaka tomu je možné kontrolovať zaťaženie jednotlivých klientov aj celého systému.
Limit pre TCP spojenie sa kontroluje ešte pred autentifikáciou klienta, zatiaľ čo limit pre účet sa uplatňuje až po úspešnej autentifikácii.
Konkrétny algoritmus a jeho parametre sa určujú prostredníctvom konfigurácie sieťovej brány. Builder podľa `GatewayConfigSettings` vytvorí príslušné factory; na vytváranie jednotlivých limiterov potom slúži ich metóda `create()`. `MetricsRateLimiter` navyše rozširuje existujúci limiter o zaznamenávanie počtu prijatých a zamietnutých požiadaviek bez zmeny jeho pôvodnej implementácie.

V spúšťanej aplikácii je aktuálne zvolený `FixedWindow` s limitom 10 správ za sekundu pre spojenie a 50 správ za sekundu pre účet. Po prepnutí na `TokenBucket` sa použijú kapacity 10 a 50 tokenov a rýchlosti dopĺňania 5 a 20 tokenov za sekundu. Ak sa pri samostatnom vytváraní `TcpGateway` neodovzdá factory, brána použije predvolený `TokenBucket`.

### Distribúcia zmien
Na oznamovanie zmien slúži rozhranie `IOrderBookObserver` s metódou `on_delta()`. `OrderBookPublisher` vo vnútri procesora odkazuje na jeho autoritatívnu knihu, uchováva registrovaných pozorovateľov a po úspešnej operácii porovná snapshot pred zmenou a po nej. Z neprázdneho rozdielu zostaví `OrderBookDelta`, ktorý obsahuje sekvenciu a zoznam operácií `AddOrder`, `UpdateOrder` alebo `RemoveOrder`.

`MatchingEngineApplication` pripraví `OrderBookSubscriber` z počiatočného snapshotu procesora a cez `RequestProcessor::subscribe()` prihlási `MessageChannelSimulator`. V aplikácii kanál používa režim `Immediate`: prijatú deltu odovzdá odberateľovi okamžite v rovnakom pracovnom vlákne. Odberateľ kontroluje poradie sekvencií a aplikuje zmeny na svoju repliku. Zamietnuté požiadavky ani opakovanie rovnakého `request_id` nevytvárajú nové oznámenie.

V samostatnom režime `Manual` kanál uchováva delty vo fronte a umožňuje simulovať ich doručenie, stratu, zmenu poradia alebo duplicitu. Pri zistenej medzere odberateľ čaká na nový snapshot. Snímkovanie a porovnávanie celých kníh je demonštračné riešenie; pri veľkom počte objednávok by bolo vhodné vytvárať delty priamo z vykonaných zmien.

Nových pozorovateľov možno pridávať cez rozhranie procesora bez úprav knihy objednávok. Registrácia, odhlásenie a odoberanie snapshotov sa vykonávajú pred spustením workeru alebo po jeho zastavení a spojení vlákna.

### Bezpečnostné kontroly
Sieťová brána vyžaduje, aby sa klient pred odosielaním obchodných požiadaviek autentifikoval. Na tento účel slúži príkaz AUTH, ktorý obsahuje identifikátor účtu a prístupový token. Účty sa odovzdajú vo vstupoch `GatewayConfigSettings`. Director zavolá stavebný krok `build_accounts()` a builder ich vloží do výslednej konfigurácie.
Po úspešnej autentifikácii je spojenie priradené ku konkrétnemu účtu. Každá ďalšia požiadavka musí obsahovať rovnaký identifikátor účtu, aký bol použitý pri autentifikácii. Tým sa zabraňuje tomu, aby klient prostredníctvom svojho spojenia vykonával operácie pod cudzím účtom.
Kontrola vlastníctva sa vykonáva aj pri rušení a nahrádzaní existujúcich objednávok. Okrem toho validačný mechanizmus kontroluje maximálnu veľkosť objednávky a pozičné limity účtu. Pri porušení niektorej z podmienok sa požiadavka zamietne.
V aktuálnej implementácii TCP brána počúva iba na lokálnom rozhraní `127.0.0.1`. Komunikácia navyše nie je šifrovaná pomocou TLS, preto je riešenie určené predovšetkým na lokálne použitie a demonštráciu mechanizmov autentifikácie a autorizácie, nie na nasadenie do nedôveryhodnej siete.

\clearpage
# Programátorská príručka
## Požiadavky a kompilácia
Projekt vyžaduje operačný systém Linux, kompilátor podporujúci C++20 (napr. GCC alebo Clang) a CMake vo verzii aspoň 3.20. Nasledujúce príkazy sa spúšťajú z koreňa repozitára predmetu:
```bash
cd sp/matching-engine
cmake -S . -B build
cmake --build build -j$(nproc)
```

## Spustenie aplikácie
Pred spustením sieťovej brány je potrebné nastaviť prihlasovacie údaje účtu:
```bash
export MATCHING_ENGINE_ACCOUNT_ID=1001
export MATCHING_ENGINE_ACCOUNT_TOKEN=secret123
```

Následne sa aplikácia spustí príkazom:
```bash
./build/matching_engine_network
```
Spustením sa aktivuje TCP server, ku ktorému sa môžu pripájať klienti.

\clearpage
## Rozšírenie projektu
Projekt umožňuje rozšírenie viacerých častí bez potreby meniť celú existujúcu implementáciu.
- **Pridanie nového typu požiadavky:** Najskôr sa definuje dátový typ požiadavky a doplní sa do variantu `ClientRequest` v `request_validation.h`. Potom sa vytvorí implementácia `ICommand`, doplní sa jej výber v `RequestProcessor::execute()` a príslušná vykonávacia metóda procesora. Ak príkaz volá súkromnú metódu procesora, sprístupní sa jej ako existujúcim `friend` triedam. Treba rozšíriť validáciu, určenie účtu a podľa operácie aj aktualizáciu rizikového stavu. Pri sprístupnení cez TCP sa doplní variant `Command`, parser a určenie účtu v `AccountRequestProxy`. Ak má byť požiadavka podporovaná binárnym protokolom a replayom, doplní sa aj jej kódovanie, dekódovanie a výpočet kontrolných súčtov. Pri nekompatibilnej zmene sa zvýši verzia formátu. Jadro podporuje `ReplaceOrder`, textový TCP parser však prijíma iba `NEW` a `CANCEL`.

- **Pridanie nového algoritmu obmedzovania požiadaviek:** Nový algoritmus musí implementovať `IRateLimiter` a jeho factory rozhranie `IRateLimiterFactory`. Nová hodnota sa doplní do `RateLimiterStrategy` a jej factory do `GatewayConfigBuilder::make_strategy_factory()`. Existujúce algoritmy sa prepínajú v `tcp_gateway_main.cpp`: ponechá sa aktívne práve jedno priradenie `connection_strategy` a jedno `account_strategy`, ostatné alternatívy sa zakomentujú. Limity sa nastavia vo vstupoch `GatewayConfigSettings` a aplikácia sa znovu zostaví. Na pridanie ďalšej realizácie konfigurácie sa implementujú stavebné kroky rozhrania `IGatewayConfigBuilder`. Director zostáva spoločný.

- **Pridanie nového pozorovateľa:** Nová trieda implementuje `IOrderBookObserver::on_delta()`. Inštancia sa pred spustením workeru registruje cez `RequestProcessor::subscribe()` a musí zostať nažive počas odberu. Pred zánikom sa odhlási cez `unsubscribe()`. Odberateľ udržiavajúci repliku sa najprv inicializuje pomocou `processor.snapshot()`. Príklad okamžitého doručovania:

```cpp
RequestProcessor processor;
OrderBookSubscriber subscriber;
(void)subscriber.on_snapshot(processor.snapshot());
MessageChannelSimulator channel(
    subscriber, MessageChannelSimulator::DeliveryMode::Immediate);
processor.subscribe(channel);

const auto result = processor.process(
    1, NewOrder{101, Side::Buy, 100, 10, 1001});

processor.unsubscribe(channel);
```

Takýmto spôsobom je možné dopĺňať funkcionalitu projektu pri zachovaní existujúcich rozhraní a oddelenia jednotlivých komponentov.

\clearpage
# Používateľská príručka
## Pripojenie k serveru
Po spustení aplikácie server počúva na adrese `127.0.0.1` a porte `9000`. Klient sa môže pripojiť napríklad pomocou nástroja Netcat:
```bash
nc 127.0.0.1 9000
```

## Autentifikácia
Pred odosielaním požiadaviek sa musí klient autentifikovať pomocou príkazu:
```text
AUTH <account_id> <token>
```

Identifikátor účtu a prístupový token poskytuje konfigurácia servera. Po úspešnej autentifikácii server odpovie `OK AUTHENTICATED`.

## Dostupné operácie
Textové TCP rozhranie podporuje dva typy operácií s objednávkami. Nahradenie objednávky `REPLACE` je dostupné cez API jadra a binárny kodek, nie cez toto textové rozhranie.
- **Vytvorenie objednávky (NEW)** – vytvorí novú nákupnú alebo predajnú objednávku.
```text
NEW <account_id> <order_id> <BUY|SELL> <price> <quantity>
```

- **Zrušenie objednávky (CANCEL)** – odstráni existujúcu objednávku z knihy objednávok.
```text
CANCEL <account_id> <order_id>
```

Všetky číselné hodnoty musia byť v povolenom rozsahu. Identifikátor účtu v požiadavke musí zodpovedať účtu použitému pri autentifikácii. Identifikátory aktuálne evidovaných objednávok musia byť jedinečné a klient môže rušiť iba objednávky patriace jeho účtu.

## Odpovede servera
Po prijatí a spracovaní požiadavky TCP brána odošle odpoveď `OK`, ak bola požiadavka úspešne vykonaná. V prípade chyby odošle odpoveď začínajúcu `ERROR`, ktorá obsahuje dôvod zamietnutia, napríklad neplatné údaje, prekročenie limitu alebo neexistujúcu objednávku.
