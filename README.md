# stream-heavy-hitters

Projekt iz predmeta Napredni algoritmi i strukture podataka, u C++20.
Cilj je približno brojanje učestalosti pomoću Count-Min Sketch strukture
i pronalaženje Heavy Hitters / Top-K elemenata u tokovima podataka.
Dogovorena arhitektura opisana je u [ARCHITECTURE.md](ARCHITECTURE.md).

Trenutno je implementirana samo početna infrastruktura: CMake konfiguracija,
konzolna aplikacija za provjeru builda i CTest provjera njenog pokretanja.
Algoritamske komponente još nisu implementirane.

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

Očekivani ispis:

```text
stream-heavy-hitters: build OK
```

Test `demo_smoke` provjerava da se aplikacija može pokrenuti i ispisati
očekivanu poruku. Ne provjerava algoritamsku ispravnost. Testiranje se može
isključiti opcijom `-DBUILD_TESTING=OFF`.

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

CMake Tools prije pokretanja automatski izgradi program. Ispis
`stream-heavy-hitters: build OK` pojavljuje se u VS Code terminalu.
Istu radnju možeš pokrenuti komandom **CMake: Run Without Debugging**
iz Command Palette.

Code Runner ekstenzija nije potrebna. Za standardno pokretanje koristi
konfiguraciju **stream_hh_demo (CMake)**; opcije **build active file**
preskaču CMake konfiguraciju projekta.
Ako već koristiš drugi generator, uskladi `cmake.generator` u
`.vscode/settings.json` i koristi odgovarajući build direktorij.

Opis pokretanja prati [službene CMake Tools upute](https://github.com/microsoft/vscode-cmake-tools/blob/main/docs/debug-launch.md#run-without-debugging).

### Ako pokretanje ne uspije

- Ako u terminalu piše **C/C++: gcc.exe build active file** i pojavljuje se
  `undefined reference` na `std::cout` ili C++ stream operatore, pokrenut je
  zaseban build aktivne datoteke pomoću `gcc.exe`, bez potrebnog povezivanja
  C++ standardne biblioteke. Koristi opisano **CMake dugme u donjoj traci**;
  CMake za ovaj projekt bira C++ compiler i odgovarajuće povezivanje.
- Poruka koja spominje `cmakeDebugType`, `script` i `scriptPath` odnosi se
  na debugger za CMake skripte. Za pokretanje naše aplikacije koristi
  **CMake: Run Without Debugging** ili isto CMake dugme **▶**.
- Program nakon ispisa odmah završava. To je očekivano: početna aplikacija
  samo ispisuje poruku i vraća izlazni kod `0`. Poruka ostaje u terminalu.

## Postepeni razvoj i podjela rada

- U ovoj saradnji razvijamo univerzalno heširanje stringova i Count-Min Sketch.
- Kolegica preuzima Heavy Hitters / Top-K modul.
- Prije povezivanja modula usaglasit ćemo CMS interfejs i pravila ažuriranja,
  uz razmatranje indeksiranog min-heapa i zastarjelih CMS procjena.
- Matematičku konstrukciju univerzalnog heširanja i njene garancije
  razmotrit ćemo prije implementacije.

Direktorije `include/stream_hh/`, `src/` i `tests/` dodat ćemo kada dođu
odgovarajući implementacijski koraci. Svaki korak zahtijeva pregled i
eksplicitno prihvatanje prije prelaska na narednu komponentu.
