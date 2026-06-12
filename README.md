# IPK Projekt 2 – Reliable Data Transfer over UDP

**Autor:** Andrej Vadovský (xvadova00)  
**Dátum:** 3.5. 2026

---

## 1. Prehľad projektu

Projekt implementuje spoľahlivý prenos bajtového toku nad nespoľahlivým protokolom UDP. Keďže UDP neposkytuje garanciu doručenia, poradia ani detekcie duplikátov, bol navrhnutý a implementovaný vlastný aplikačný protokol RDT (Reliable Data Transfer), inšpirovaný princípmi TCP.

Aplikácia pozostáva z jediného spustiteľného súboru `ipk-rdt`, ktorý môže fungovať v režime klienta (`-c`) alebo servera (`-s`).

---

## 2. Inštrukcie na preklad a spustenie

### Preklad

```bash
make
```

### Spustenie

**Server** (prijíma súbor):
```bash
./ipk-rdt -s -p PORT [-a ADDRESS] [-o OUTPUT] [-w TIMEOUT]
```

**Klient** (odosiela súbor):
```bash
./ipk-rdt -c -a HOST -p PORT [-i INPUT] [-w TIMEOUT]
```

### Parametre

| Parameter | Popis |
|-----------|-------|
| `-s` | Spustí server (prijímaciu stranu) |
| `-c` | Spustí klienta (odosielaciu stranu) |
| `-p PORT` | UDP port |
| `-a ADDRESS` | Adresa servera (klient) alebo lokálna adresa (server, voliteľné) |
| `-i INPUT` | Vstupný súbor (default: stdin, `-` pre stdin) |
| `-o OUTPUT` | Výstupný súbor (default: stdout, `-` pre stdout) |
| `-w TIMEOUT` | Maximálny čas bez progresu v sekundách (default: 1) |
| `-h`, `--help` | Zobrazí pomocnú správu a ukončí sa s kódom 0 |

### Príklady použitia

```bash
# Prenos súboru
./ipk-rdt -s -p 9000 -o received.bin
./ipk-rdt -c -a 127.0.0.1 -p 9000 -i sample.bin

# Prenos stdin na stdout
./ipk-rdt -s -p 9000
printf 'IPK\n' | ./ipk-rdt -c -a 127.0.0.1 -p 9000

# IPv6
./ipk-rdt -s -p 9000 -o out.bin
./ipk-rdt -c -a ::1 -p 9000 -i in.bin
```

---

## 3. Návrh protokolu

### 3.1 Formát hlavičky paketu

Každý UDP datagram obsahuje vlastnú hlavičku nasledovanú dátami. Celková veľkosť paketu (hlavička + dáta) nepresahuje 1200 bajtov.

```
 0               1               2               3
 0 1 2 3 4 5 6 7 0 1 2 3 4 5 6 7 0 1 2 3 4 5 6 7 0 1 2 3 4 5 6 7
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                        id (32 bitov)                           |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                         seq (32 bitov)                         |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|                         ack (32 bitov)                         |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|        checksum (16 bitov)    |    type (16 bitov)             |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|       data_size (16 bitov)    |        dáta (max 1100 B)       |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+                               +
|                            ...                                 |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

| Pole | Veľkosť | Popis |
|------|---------|-------|
| `id` | 32 b | Náhodný identifikátor spojenia (generovaný klientom) |
| `seq` | 32 b | Sekvenčné číslo paketu |
| `ack` | 32 b | Potvrdzovacie číslo |
| `checksum` | 16 b | Internet checksum (RFC 1071) cez celý paket |
| `type` | 16 b | Typ paketu (viď tabuľku nižšie) |
| `data_size` | 16 b | Počet platných bajtov v poli dát |
| `data` | max 1100 B | Posielané dáta |

### 3.2 Typy paketov

| Hodnota | Názov | Popis |
|---------|-------|-------|
| `0` | INIT | Inicializačný paket (SYN) – klient začína spojenie |
| `1` | DATA | Dátový paket |
| `2` | FIN | Ukončovací paket – klient signalizuje koniec prenosu |
| `3` | ACK | Potvrdenie prijatia paketu |
| `4` | INIT_ACK | Potvrdenie inicializácie (SYN-ACK) – server akceptuje spojenie |

### 3.3 Integrita dát

Každý paket je chránený 16-bitovým Internet checksumom (RFC 1071) vypočítaným nad celou štruktúrou hlavičky vrátane dát. Pri výpočte je pole `checksum` nastavené na 0. Poškodené alebo skrátené pakety sú zahodené.

---

## 4. Nadviazanie spojenia

Spojenie je inicializované klientom pred začiatkom prenosu dát:

```
Klient                              Server
  |--- INIT (type=0,id=X)-----------> |
  |<-- INIT_ACK (type=4) ------------ |
  |         [prenos dát]              |
```

1. Klient vygeneruje náhodný `id` a odošle INIT paket.
2. Server overí checksum, uloží `id`, zavolá `connect()` na adresu klienta a odpovie INIT_ACK.
3. Klient začne prenos dát.

Klient opakuje odosielanie INIT každých 50 ms, pokiaľ nedostane INIT_ACK. Ak nedôjde k progresu počas `TIMEOUT` sekúnd, aplikácia skončí s chybou.

---

## 5. Prenos dát

### 5.1 Segmentácia

Vstupný bajtový tok je rozdelený na segmenty veľkosti až 1100 bajtov. Každý segment dostane sekvenčné číslo a je zabalený do DATA paketu (type=1).

### 5.2 Sliding Window (Go-Back-N)

Implementácia používa mechanizmus posuvného okna (sliding window) s prístupom Go-Back-N:

- Klient udržiava okno nepotvrdených paketov.
- Všetky pakety v okne sú odoslané naraz bez čakania na individuálne ACK.
- Pri prijatí ACK sa okno posúva: potvrdené pakety sú odstránené a na ich miesto sú načítané nové dáta zo vstupu.
- Pri strate (vypršaní retransmit timera) sú retransmitované všetky nepotvrdené pakety.

```
Klient                              Server
  |--- DATA(seq=0) ----------------> |
  |--- DATA(seq=1) ----------------> |
  |--- DATA(seq=2) ----------------> |
  |<-- ACK(ack=0) ------------------ |
  |<-- ACK(ack=1) ------------------ |
  |<-- ACK(ack=2) ------------------ |
  |--- DATA(seq=3) ----------------> | (okno sa posúva)
  |         ...                      |
```

Velkosť okna je 500 paketov a každý paket má 1100 bajtov. Dokopy sa odošle zhruba 550 KB.

### 5.3 Spracovanie out-of-order paketov

Server spracuje iba pakety s očakávaným sekvenčným číslom. Pakety mimo poradia sú zahodené. Server posiela ACK pre každý správne prijatý paket.

### 5.4 Detekcia duplikátov

Duplicitné pakety (rovnaké `seq` a `id`) sú serverom ignorované – server odošle ACK, ale dáta nezapíše znovu.

---

## 6. Potvrdzovanie a retransmisia

- Server potvrdí každý správne prijatý DATA paket odoslaním ACK s príslušným `ack` číslom.
- Klient sleduje prijaté ACK a posúva okno.
- Ak vyprší retransmit timer bez prijatia nových ACK, klient retransmituje všetky nepotvrdené pakety v okne.
- Ak nedôjde k žiadnemu progresu (novému ACK) počas `TIMEOUT` sekúnd, aplikácia skončí s kódom 1.

---

## 7. Ukončenie spojenia

Po odoslaní všetkých dát klient odošle FIN paket (type=2):

```
Klient                              Server
  |--- FIN (type=2, seq=N) -------->    |
  |<-- ACK (type=3, ack=N) ---------    |
  |                                     |
  [klient aj server ukončia sa s kódom 0]
```

Server po prijatí FIN zapíše prípadné zostávajúce dáta, odpovie ACK a ukončí sa. Klient čaká na ACK a následne končí. Ak ACK nepríde, klient retransmituje FIN každých 200 ms. Ak pošle FIN 10x a odpoveď nepríde, klient končí.

---

## 8. Identifikácia spojenia

Každý prenos je identifikovaný 32-bitovým `id` náhodne generovaným klientom pri štarte (`rand()` inicializovaný pomocou `srand(time(NULL))`). Server overuje `id` v každom prijatom pakete a ignoruje pakety s nesprávnym `id`. Tým je zabezpečená ochrana voči zmäteniu paketov z rôznych prenosov.

---

## 9. Timeout a ukončenie

Špecifikácia rozlišuje dva časovače:

| Časovač | Hodnota | Účel |
|---------|---------|------|
| Retransmit timer | 50 ms | Opätovné odoslanie nepotvrdených paketov |
| Progress timeout | `-w TIMEOUT` sekúnd | Ukončenie pri absencii progresu |

Za progres sa považuje:
- prijatie nového (predtým neviditeľného) ACK,
- prijatie nového DATA paketu so správnym sekvenčným číslom,
- úspešný krok handshaku alebo ukončenia.

Ak nedôjde k progresu počas `TIMEOUT` sekúnd, aplikácia vypíše chybovú správu na `stderr` a ukončí sa s nenulových exit kódom.

---

## 10. Podpora IPv4 a IPv6

Adresa servera je resolvovaná pomocou `getaddrinfo()` s `AF_UNSPEC`, čo umožňuje transparentnú podporu IPv4 aj IPv6. Typ socketu (`AF_INET` / `AF_INET6`) je zvolený podľa výsledku resolvingu.

Server pri absencii parametra `-a` použije `AI_PASSIVE` flag, čo zodpovedá `0.0.0.0` (IPv4) alebo `::` (IPv6) – počúva na všetkých dostupných rozhraniach.

---

## 11. Spracovanie signálov

Aplikácia zachytáva signály `SIGTERM` a `SIGINT`. Pri ich prijatí sú korektne zatvorené otvorené sockety a súbory. Aplikácia nezanecháva dočasné súbory.

---

## 12. Testovanie

### 12.1 Prostredie

- OS: Ubuntu 24.04 (x86\_64)
- Kompilátor: GCC 13, `-std=c11 -pedantic -Wall -Wextra`
- Sieťová emulácia: `tc netem` (vyžaduje root pre sieťové testy)

### 12.2 Spustenie testov

```bash
make test
```

Testy sú implementované v jazyku C (`tests/test_rdt.c`). Súbor obsahuje tri sekcie: parser testy, prenosové testy a sieťové testy (sekcia 3 vyžaduje root pre `tc netem`).

### 12.3 Popis testovacích scenárov

#### Sekcia 1: Parser testy

Testujú správanie parsera pri neplatných alebo chýbajúcich argumentoch. Overujú, že program skončí s nenulovým exit kódom a vypíše chybovú správu na `stderr`.

| Test | Čo sa testuje | Prečo | Očakávaný výstup |
|------|--------------|-------|-----------------|
| Neznámy prepínač `-x` | Detekcia neznámych argumentov | Program nesmie ticho ignorovať neznáme prepínače | exit ≠ 0 |
| Kombinácia `-s` a `-c` | Vzájomne vylučujúce prepínače | Zadanie vyžaduje práve jeden z `-s`/`-c` | exit ≠ 0 |
| Chýbajúci port (server) | Povinný argument `-p` | Bez portu server nemôže viazať socket | exit ≠ 0 |
| Chýbajúci port (klient) | Povinný argument `-p` | Bez portu klient nevie, kam sa pripojiť | exit ≠ 0 |
| Chýbajúca adresa (klient) | Povinný argument `-a` | Klient musí vedieť adresu servera | exit ≠ 0 |
| `--help` | Výpis nápovedy | Zadanie vyžaduje exit 0 pri `--help` | exit 0 |

#### Sekcia 2: Prenosové testy (čistý kanál)

Overujú bajtovú zhodu výstupného súboru so vstupným pri ideálnych sieťových podmienkach (loopback, žiadna strata).

| Test | Veľkosť | Prečo |
|------|---------|-------|
| Prázdny súbor | 0 B | Hraničný stav – handshake a FIN bez dát |
| Jeden byte | 1 B | Minimálny prenos |
| Malý súbor | 10 KB | Základná funkčnosť jedného okna |
| Stredný súbor | 50 KB | Viacero kôl posuvného okna |
| Veľký súbor | 200 KB | Záťažový test, mnoho iterácií okna |
| Binárne dáta | 50 KB (rand) | Správna práca s ľubovoľnými hodnotami bajtov |
| stdin → stdout | reťazec | Prenos bez súborov cez štandardné vstupy/výstupy |

#### Sekcia 3: Sieťové testy (tc netem, vyžaduje root)

Simulujú reálne sieťové podmienky pomocou Linux `tc netem`. Overujú odolnosť protokolu voči strate, duplikácii, preusporiadaniu a oneskoreniu paketov.

| Test | Podmienka | Veľkosť | Prečo |
|------|-----------|---------|-------|
| Strata paketov 5% | `loss 5%` | 80 KB | Základná odolnosť voči strate |
| Strata paketov 15% | `loss 15%` | 80 KB | Zvýšená strata, viac retransmisií |
| Strata paketov 30% | `loss 30%` | 50 KB | Stresový test retransmisie |
| Duplikácia 15% | `duplicate 15%` | 80 KB | Detekcia a zahadzovanie duplikátov |
| Preusporiadanie 20% | `delay 80ms reorder 20%` | 80 KB | Správne spracovanie out-of-order paketov |
| Jitter ±50 ms | `delay 20ms 50ms` | 80 KB | Variabilné oneskorenie |
| Pevné oneskorenie 100 ms | `delay 100ms` | 50 KB | Vysoký RTT, dlhé čakanie na ACK |
| Kombinácia | `loss 10% dup 8% delay 10ms` | 60 KB | Kombinácia viacerých sieťových chýb |

### 12.4 Výsledky testovania

Všetky prenosové testy (sekcia 1 a 2) skončili s binárnou zhodou vstupného a výstupného súboru (PASS). Parser korektne detegoval neplatné kombinácie prepínačov. Sieťové testy (sekcia 3) taktiež prešli pri spustení s root právami.

```
╔══════════════════════════════════════════════════════╗
║          IPK-RDT Automated Test Suite               ║
╚══════════════════════════════════════════════════════╝

=== SEKCIA 1: PARSER TESTY ===
Parser Test: Neznámy prepínač -x                        [PASS]
Parser Test: Kombinácia -s a -c                         [PASS]
Parser Test: Chýbajúci port (server)                    [PASS]
Parser Test: Chýbajúci port (klient)                    [PASS]
Parser Test: Chýbajúca adresa (klient)                  [PASS]
Parser Test: --help vracia exit 0                       [PASS]

=== SEKCIA 2: PRENOSOVÉ TESTY (čistý kanál) ===
Transfer Test: Prázdny súbor (0 B)                      [PASS]
Transfer Test: Jeden byte (1 B)                         [PASS]
Transfer Test: Malý súbor (10 KB)                       [PASS]
Transfer Test: Stredný súbor (50 KB)                    [PASS]
Transfer Test: Veľký súbor (200 KB)                     [PASS]
Transfer Test: Binárne dáta (50 KB)                     [PASS]
Transfer Test: stdin -> stdout                          [PASS]

=== SEKCIA 3: SIEŤOVÉ TESTY (tc netem, vyžaduje root) ===
Network Test: Strata paketov 5%                         [PASS]
Network Test: Strata paketov 15%                        [PASS]
Network Test: Strata paketov 30%                        [PASS]
Network Test: Duplikácia 15%                            [PASS]
Network Test: Preusporiadanie 20%                       [PASS]
Network Test: Jitter ±50ms                              [PASS]
Network Test: Pevné oneskorenie 100ms                   [PASS]
Network Test: Kombinácia: loss=10% dup=8% delay=10ms    [PASS]

══════════════════════════════════════════════════════
  Výsledky: 21 PASSED  |  0 FAILED  |  Celkom: 21
══════════════════════════════════════════════════════
```

---

## 13. Architekúra kódu

Projekt je rozdelený do nasledujúcich modulov:

| Súbor | Obsah |
|-------|-------|
| `ipk-rdt.c` | Hlavný vstupný bod, inicializácia socketu, volanie prenosových funkcií |
| `parser.c` | Spracovanie argumentov príkazového riadku (`getopt_long`) |
| `get_addr.c` | Resolvovanie hostname/IP pomocou `getaddrinfo()` |
| `create_socket.c` | Vytvorenie UDP socketu (IPv4/IPv6), nastavenie `SO_RCVTIMEO` |
| `rec_send.c` | Implementácia protokolu – `sendFILE()` a `recvFILE()` |
| `filling_header.c` | Naplnenie hlavičky paketu a výpočet checksumu |
| `checksum.c` | Implementácia Internet checksum (RFC 1071) |
| `files.c` | Otvorenie vstupného/výstupného súboru alebo stdin/stdout |
| `config.h` | Definícia konfiguračnej štruktúry a stavových kódov |

---

## 14. Známe obmedzenia

Nie sú známe žiadne obmedzenia.

---

## 15. Použitie AI

Dokumentácia (README.md) a automatizované testy boli vygenerované nástrojom Claude 4.6 (Anthropic) a následne skontrolované autorom. Samotná implementácia protokolu a logika programu sú dielom autora.

uml.png bolo vygenerované CHATGPT.

---

## 16. UML
![diagram](uml.png)

## 17. Referencie

POSTEL, Jon. *RFC 768: User Datagram Protocol*. Internet Engineering Task Force, 1980. Dostupné z: https://datatracker.ietf.org/doc/html/rfc768

POSTEL, Jon. *RFC 793: Transmission Control Protocol*. Internet Engineering Task Force, 1981. Dostupné z: https://datatracker.ietf.org/doc/html/rfc793

BRADEN, R. *RFC 6298: Computing TCP's Retransmission Timer*. Internet Engineering Task Force, 2011. Dostupné z: https://datatracker.ietf.org/doc/html/rfc6298

DEERING, Stephen a Robert HINDEN. *RFC 8200: Internet Protocol, Version 6 (IPv6) Specification*. Internet Engineering Task Force, 2017. Dostupné z: https://datatracker.ietf.org/doc/html/rfc8200

BRADEN, R., BORMAN, D. a C. PARTRIDGE. *RFC 1071: Computing the Internet Checksum*. Internet Engineering Task Force, 1988. Dostupné z: https://datatracker.ietf.org/doc/html/rfc1071

NES@FIT. *IPK-Project2*. Gitea. Dostupné z: https://git.fit.vutbr.cz/NESFIT/IPK-Project2

`clock_gettime(2)` — Linux manual page. Man7.org. Dostupné z: https://man7.org/linux/man-pages/man2/clock_gettime.2.html

`getaddrinfo(3)` — Linux manual page. Man7.org. Dostupné z: https://man7.org/linux/man-pages/man3/getaddrinfo.3.html