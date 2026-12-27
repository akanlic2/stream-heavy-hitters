# stream-heavy-hitters

Projekt iz predmeta Napredni algoritmi i strukture podataka, u C++20.
Cilj je približno brojanje učestalosti pomoću Count-Min Sketch strukture
i pronalaženje Heavy Hitters / Top-K elemenata u tokovima podataka.
Dogovorena arhitektura opisana je u [ARCHITECTURE.md](ARCHITECTURE.md).

Implementirani su univerzalno heširanje stringova, Count-Min Sketch i
Heavy Hitters / Top-K modul (indeksirani min-heap s mapom kandidata), uz
interaktivnu konzolnu demonstraciju i automatizovane testove.
Odluke, matematičko obrazloženje i evidencija provjera nalaze se u
[ODLUKE.md](ODLUKE.md). Smjernice za povezivanje Top-K modula s CMS-om
nalaze se u [vodiču za Heavy Hitters / Top-K](HEAVY_HITTERS_VODIC.md).

**Ograničenje:** Top-K lista je približna. Frekvencije su CMS procjene,
koje nikad ne potcjenjuju, ali kolizije ih mogu povećati. Modul prati
najviše `M` kandidata, pa ključ koji je jednom izbačen ili nikad nije ušao
ne može se vratiti u listu sve dok ponovo ne prestigne najslabijeg kandidata.
Ne garantujemo tačno članstvo ni redoslijed Top-K liste; ovo nije
Space-Saving algoritam.

## Dokumenti

| Dokument | Čemu služi |
|---|---|
| `README.md` | šta je projekt, kako se gradi i pokreće |
| [ARCHITECTURE.md](ARCHITECTURE.md) | kratak algoritamski pregled |
| [ODLUKE.md](ODLUKE.md) | sve odluke, matematičko obrazloženje i evidencija provjera |
| [HEAVY_HITTERS_VODIC.md](HEAVY_HITTERS_VODIC.md) | vodič za Top-K modul |
| [results/EKSPERIMENTI.md](results/EKSPERIMENTI.md) | eksperimenti: hipoteze, komande, rezultati |
| [results/README.md](results/README.md) | značenje kolona u CSV datotekama |
| [docs/PLAN_dio_1_A-D.md](docs/PLAN_dio_1_A-D.md) | plan rada, napisan prije implementacije |

## Rezultati ukratko

Mjereno na Zipf toku od 1.000.000 elemenata (`s = 1`, 80.828 različitih
ključeva), uz `w = 257`, `d = 5`, `K = 10` i `M = 40`, prosjek preko 10
seedova heš funkcija:

- Recall@10 je 0,99, a prosječna greška procjene 1764,9, ispod `N / w`.
  Širina `w = 4099` smanjuje grešku na 58,0, uz recall 1.
- CMS i kandidati zauzimaju 82,51 puta manje memorije od donje granice
  egzaktnog brojanja.
- Obrada traje oko 108 ns po elementu, tj. oko 9,2 miliona elemenata u
  sekundi (Release build, AMD Ryzen 5 5625U).
- Top-K je najteži kada je raspodjela ravnomjerna (`s = 0,5`: recall 0,74)
  i kada teški ključevi dođu samo na početku toka uz mali `M`.

Detalji, ograničenja i sve komande za ponavljanje mjerenja su u
[results/EKSPERIMENTI.md](results/EKSPERIMENTI.md) i u
[ODLUKE.md](ODLUKE.md), odjeljak 13.

## Potrebni alati

- C++ compiler s podrškom za C++20.
- CMake 3.20 ili noviji.
- Build alat za odabrani CMake generator, npr. Ninja ili Visual Studio/MSBuild.

Nema vanjskih C++ biblioteka niti preuzimanja zavisnosti.

## Izgradnja i provjera

Iz korijena projekta, uz podrazumijevani CMake generator:

```powershell
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Za Ninja generator, u okruženju u kojem je compiler dostupan:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
.\build\stream_hh_demo.exe
```

Na Linuxu je putanja za pokretanje `./build/stream_hh_demo`.
Kod Visual Studio generatora aplikacija je obično u
`build/Debug/stream_hh_demo.exe`. Generator se bira pri prvoj konfiguraciji;
za drugi generator koristi drugi build direktorij ili ukloni prethodni build.

### Interaktivna demonstracija

Program na početku traži `K`, broj adresa u Top-K listi. Zatim u petlji
čita jednu IP adresu po liniji i nakon svake ispisuje CMS procjenu za tu
adresu i trenutnu približnu Top-K listu. Kraj: **Ctrl+Z pa Enter** na
Windowsu, **Ctrl+D** na Linuxu.

Ostali parametri su konstante na vrhu `app/main.cpp` i mijenjaju se ručno:

| Konstanta | Vrijednost | Značenje |
|---|---|---|
| `candidates_per_k` | 4 | broj praćenih kandidata `M = 4 * K` |
| `seed` | 42 | seed heš funkcija; isti seed daje iste rezultate |
| `cms_width` | 257 | širina CMS-a `w`, prost broj >= 257 |
| `cms_depth` | 5 | dubina CMS-a `d` |
| `max_key_length` | 256 | najduži ključ u bajtovima |

Primjer sesije (ulaz je unesen nakon promptova; prikazan je kraj):

```text
K, broj adresa u Top-K listi: 2
Konfiguracija: K=2, M=8, seed=42, w=257, d=5, max. duzina kljuca=256 B
...
IP adresa: 192.0.2.1
Procijenjen broj pojavljivanja (CMS): 3
Priblizna Top-2 lista (CMS procjene):
  1. 192.0.2.1  3
  2. 10.0.0.1  1

IP adresa: 10.0.0.1
Procijenjen broj pojavljivanja (CMS): 2
Priblizna Top-2 lista (CMS procjene):
  1. 192.0.2.1  3
  2. 10.0.0.1  2
```

Razmaci s krajeva linije se uklanjaju, a prazne linije preskaču. Adresa
se ne validira niti normalizuje: `010.0.0.1` i `10.0.0.1` su različiti
ključevi. Isti program radi i za druge vrste ključeva, npr. hashtagove.
Prikazane procjene dobijene su za seed `42` u provjerenom GCC/libstdc++
okruženju; druga implementacija standardne biblioteke može dati drugi rezultat.

### Evaluacija tačnosti i brzine

Program `stream_hh_eval` obrađuje tok iz datoteke, ispisuje rezultate u
konzoli i dopisuje jedan red u CSV. Za mjerenja koristi Release build:

```powershell
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build-release
ctest --test-dir build-release --output-on-failure
```

Opšti oblik komande; umjesto riječi velikim slovima upiši svoje vrijednosti:

```powershell
.\build-release\stream_hh_eval.exe --mode REZIM --input ULAZNA_DATOTEKA --output IZLAZNI_CSV --k K
```

`ULAZNA_DATOTEKA` je putanja do datoteke čije ključeve želiš prebrojati.
Može imati bilo koju ekstenziju, ali mora biti običan tekst s jednim ključem
po liniji, npr. jednom IP adresom ili hashtagom. Cijela linija je jedan
ključ, pa se CSV s više kolona ne može koristiti direktno. Datoteku snimi
kao UTF-8 bez BOM oznake.

Primjeri s malim tokom `examples/eval_tiny.txt`, koji je dio projekta:

```powershell
# tačnost: poređenje s egzaktnim brojanjem
.\build-release\stream_hh_eval.exe --mode accuracy --input examples/eval_tiny.txt --output build-release/proba_tacnost.csv --k 2

# brzina: medijana više ponavljanja
.\build-release\stream_hh_eval.exe --mode speed --input examples/eval_tiny.txt --output build-release/proba_brzina.csv --k 2 --repeats 5
```

| Argument | Podrazumijevano | Značenje |
|---|---|---|
| `--mode` | obavezan | `accuracy` ili `speed` |
| `--input` | obavezan | ulazna datoteka, jedan ključ po liniji |
| `--output` | obavezan | CSV u koji se dopisuje red |
| `--k` | obavezan | veličina Top-K liste |
| `--m` | `4 * K` | najveći broj kandidata, `M >= K` |
| `--width` | 257 | širina CMS-a, prost broj >= 257 |
| `--depth` | 5 | dubina CMS-a |
| `--seed` | 42 | seed heš funkcija |
| `--repeats` | 5 | broj ponavljanja, samo za `speed` |

Prazne linije se preskaču, a razmaci su dio ključa. Ključ duži od 256
bajtova prekida program. Režimi imaju različite kolone, pa svaki traži svoju
CSV datoteku. Direktorij za izlaz mora već postojati.

### Generisanje tokova

Program `stream_hh_generate` pravi tok po Zipfovoj raspodjeli, u kojoj ključ
ranga `r` ima vjerovatnoću srazmjernu `1 / r^s`:

```powershell
mkdir data
.\build-release\stream_hh_generate.exe --output data/zipf_s1.txt --length 1000000 --keys 100000 --skew 1 --seed 1
```

| Argument | Podrazumijevano | Značenje |
|---|---|---|
| `--output` | obavezan | izlazna datoteka; postojeća se zamjenjuje |
| `--length` | obavezan | broj elemenata toka, `N` |
| `--keys` | obavezan | broj mogućih ključeva |
| `--skew` | 1 | neravnomjernost `s`, od 0 do 10 |
| `--seed` | 1 | seed toka, nezavisan od seeda heš funkcija |
| `--order` | `random` | `random`, `heavy_first` ili `heavy_last` |

`heavy_first` i `heavy_last` premještaju ključeve ranga 1–10 na početak ili
kraj istog toka. Direktorij `data/` se ne čuva u gitu: isti argumenti u istom
okruženju daju isti tok.

### Testovi

Test `demo_smoke` pokreće aplikaciju i provjerava početnu poruku.
Test `universal_hash` provjerava heširanje i validaciju parametara.
Test `count_min_sketch` provjerava CMS operacije, kolizije, validaciju i
poređenje s referentnim brojanjem po redovima. Test `heavy_hitters`
provjerava pravila prijema i zamjene kandidata, jednake procjene, granice
`k`, invarijante heapa i poređenje heapa s referentnim modelom.
Test `eval_metrics` provjerava metrike na ručno izračunatim primjerima, a
`eval_smoke` i `eval_speed_smoke` pokreću cijeli evaluacijski program.
Test `generate_smoke` pravi mali tok i provjerava njegovu statistiku.
Testiranje se može isključiti opcijom `-DBUILD_TESTING=OFF`.

Primjer upotrebe biblioteke:

```cpp
#include <stream_hh/universal_hash.hpp>

const stream_hh::UniversalHash hash{42}; // seed, width=257, max_key_length=256
const auto column = hash("192.0.2.1");
```

Širina mora biti prost broj najmanje 257. Maksimalna dužina je u bajtovima;
predug ključ izaziva `std::length_error`. Podržani su i nulti bajtovi kada
se proslijedi `std::string` ili `std::string_view` s eksplicitnom dužinom.

Primjer CMS-a:

```cpp
#include <stream_hh/count_min_sketch.hpp>

stream_hh::CountMinSketch cms{42, 257, 5, 256}; // seed, w, d, limit bajtova
cms.update("192.0.2.1");
cms.update("192.0.2.1");
const auto frequency = cms.estimate("192.0.2.1");
const auto processed = cms.total_count(); // 2
```

`update` dodaje jedno pojavljivanje i vraća novu procjenu, istu kao
`estimate` odmah poslije; povratnu vrijednost nije obavezno koristiti.
`estimate` vraća minimum brojača po
redovima i ne mijenja stanje. Procjena nikada ne potcjenjuje unesenu
frekvenciju, ali kolizije mogu povećati i procjenu ključa koji nije unesen.
Ukupan broj ažuriranja nije zbir cijele matrice: svako pojavljivanje se
računa samo jednom. Dubina `d` mora biti barem 1. Dimenzije se zadaju
direktno; nema automatske konstrukcije iz greške i pouzdanosti.

CMS ne čuva identitete ključeva i ne vraća Top-K listu. To je zadatak
Heavy Hitters modula.

Primjer Heavy Hitters modula:

```cpp
#include <stream_hh/heavy_hitters.hpp>

stream_hh::HeavyHitters hh{8, 42}; // M kandidata, seed; ostalo kao kod CMS-a
hh.process("192.0.2.1");           // jedno pojavljivanje
hh.process("192.0.2.1");
hh.process("10.0.0.1");
const auto top = hh.top_k(2);      // [{"192.0.2.1", 2}, {"10.0.0.1", 1}]
```

`HeavyHitters` sadrži vlastiti CMS i jedini ga ažurira, pa aplikacija ne
smije posebno pozivati `cms.update`. `process` ažurira CMS i zatim prema
novoj procjeni ažurira kandidata, dodaje novog ili zamjenjuje najslabijeg
kandidata ako je nova procjena strogo veća. `top_k(k)` ponovo računa CMS
procjene svih kandidata i vraća ih sortirane opadajuće, a jednake procjene
rastuće po ključu. Uslovi su `0 <= k <= M`; heap se pri tome ne mijenja.
Pravila i ograničenja opisana su u [ODLUKE.md](ODLUKE.md), odjeljak 8.

## Pokretanje dugmetom u VS Code

1. Otvori cijeli direktorij projekta preko **File > Open Folder**.
2. U panelu **Extensions** instaliraj preporučene Microsoft ekstenzije
   **CMake Tools** i **C/C++**, ako već nisu instalirane. Preporuke su
   zapisane u `.vscode/extensions.json`.
3. Ako VS Code zatraži izbor compilera, odaberi odgovarajući kit preko
   **Ctrl+Shift+P > CMake: Select a Kit**. Na računaru na kojem je projekt
   početno provjeren to je GCC 13.2.0 iz `C:/Strawberry/c/bin`.
   CMake, Ninja i compiler trebaju biti dostupni u `PATH` varijabli;
   nakon njihove instalacije ponovo pokreni VS Code.
4. Pokreni **CMake: Configure** iz Command Palette. Projekt je podešen
   da koristi Ninja generator i direktorij `build/`. Preko
   **CMake: Select Variant** odaberi **Debug**.
5. Otvori **Run and Debug** (**Ctrl+Shift+D**) i odaberi konfiguraciju
   **stream_hh_demo (CMake)**. Klikni **▶** u tom panelu ili pritisni **F5**
   za pokretanje s debuggerom. **Ctrl+F5** pokreće bez debuggera.
   Ako CMake zatraži izbor targeta, odaberi **stream_hh_demo**.

Konfiguracija u `.vscode/launch.json` dobija putanju programa od CMake Tools;
postavka `cmake.buildBeforeRun` osigurava build prije pokretanja.
Ova konfiguracija koristi GCC/GDB okruženje: `gdb` treba biti dostupan u
`PATH` varijabli. Uz MSVC compiler potrebno je prilagoditi debugger na
`cppvsdbg`. Za debugger odaberi Debug build, kako bi bile dostupne informacije
za breakpointe i pregled varijabli.

Ako koristiš dugme gore desno u editoru, u njegovom padajućem meniju odaberi
**Debug C/C++ File** ili **Run C/C++ File**, a ako se pojavi izbor konfiguracije,
odaberi **stream_hh_demo (CMake)**, umjesto prevođenja aktivne datoteke.

Prečica **Ctrl+Shift+B** sada također gradi CMake target `stream_hh_demo`,
preko `.vscode/tasks.json`.

Alternativno, klikni CMake dugme **▶** u **donjoj statusnoj traci**, pored dugmeta
   **Build** i ikone za debugger. Prelaskom miša preko njega prikazuje se
   **Launch the selected target in the terminal window**.
   Ako se pojavi izbor programa, odaberi **stream_hh_demo**.

Alternativno, otvori **CMake** panel u lijevoj bočnoj traci. U prikazu projekta,
   uz stavku **Launch**, klikni dugme **▶ Run Without Debugging**.
   Ako se pojavi izbor programa, odaberi **stream_hh_demo**.

CMake Tools prije pokretanja automatski izgradi program. Program se
pokreće u VS Code terminalu, gdje se unose `K` i IP adrese.
Istu radnju možeš pokrenuti komandom **CMake: Run Without Debugging**
iz Command Palette.

Za unos koristi pokretanje **bez debuggera** (terminal). Postojeća
debug konfiguracija ima `"externalConsole": false`, pa se ispis pod
debuggerom prikazuje u Debug Console, koja nije namijenjena unosu u
program. Za interaktivno debugiranje postavi `"externalConsole": true`
u `.vscode/launch.json` (nije provjereno u ovom okruženju).

Code Runner ekstenzija nije potrebna. Za standardno pokretanje koristi
konfiguraciju **stream_hh_demo (CMake)**; opcije **build active file**
preskaču CMake konfiguraciju projekta.
Ako već koristiš drugi generator, uskladi `cmake.generator` u
`.vscode/settings.json` i koristi odgovarajući build direktorij.

Opis pokretanja prati [službene CMake Tools upute](https://github.com/microsoft/vscode-cmake-tools/blob/main/docs/debug-launch.md#run-without-debugging).

### Ako pokretanje ne uspije

- Ako editor označi `cannot open source file "stream_hh/universal_hash.hpp"`,
  pokreni **CMake: Configure**. IntelliSense čita compiler i include putanje
  direktno iz `build/compile_commands.json`; VS Code konfiguracija uključuje
  njegovo generisanje. CMake Tools se i dalje koristi za build i pokretanje.
  Ako oznaka ostane nakon konfiguracije, pokreni **C/C++: Reset IntelliSense
  Database**, a zatim **Developer: Reload Window**. Za ručnu konfiguraciju:

  ```powershell
  cmake -S . -B build -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
  ```

- Ako u terminalu piše **C/C++: gcc.exe build active file** i pojavljuje se
  `undefined reference` na `std::cout` ili C++ stream operatore, pokrenut je
  zaseban build aktivne datoteke pomoću `gcc.exe`, bez potrebnog povezivanja
  C++ standardne biblioteke. Koristi opisano **CMake dugme u donjoj traci**;
  CMake za ovaj projekt bira C++ compiler i odgovarajuće povezivanje.
- Poruka koja spominje `cmakeDebugType`, `script` i `scriptPath` odnosi se
  na debugger za CMake skripte. Za pokretanje naše aplikacije koristi
  **CMake: Run Without Debugging** ili isto CMake dugme **▶**.
- Program čeka unos i ne završava sam. To je očekivano: završava se krajem
  ulaza (**Ctrl+Z** pa Enter na Windowsu, **Ctrl+D** na Linuxu).

## Postepeni razvoj i podjela rada

- Univerzalno heširanje stringova i Count-Min Sketch: jedan član tima.
- Heavy Hitters / Top-K modul: kolegica, prema
  [vodiču](HEAVY_HITTERS_VODIC.md).
- Za heširanje je usvojena dot-product porodica modulo prostog broja;
  dokaz, ograničenja i pseudorandom model opisani su u `ODLUKE.md`.
- Za zastarjele prioritete kandidata usvojena je politika osvježavanja
  samo pri ponovnom pojavljivanju ključa (`ODLUKE.md`, odjeljak 8).

Direktoriji `include/stream_hh/`, `src/` i `tests/` sadrže heširanje, CMS,
Heavy Hitters modul i njihove testove. Svaki korak zahtijeva pregled i
eksplicitno prihvatanje prije prelaska na narednu komponentu.

Direktorij `evaluation/` sadrži evaluacijski program i generator tokova,
`examples/` mali ulazni tok, a `results/` CSV rezultate eksperimenata i
bilješke uz njih. Demonstracija na realnom skupu podataka nije urađena.
