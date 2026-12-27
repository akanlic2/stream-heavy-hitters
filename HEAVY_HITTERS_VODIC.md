# Vodič za nastavak: Heavy Hitters / Top-K

Ovaj dokument opisuje povezivanje s postojećim CMS-om i preporuke za modul
koji preuzima kolegica. Ne predstavlja implementaciju niti mijenja dogovorenu
arhitekturu. Preporuke i otvorene odluke treba usaglasiti prije kodiranja.

## 1. Šta već postoji

- [Arhitektura](ARCHITECTURE.md) određuje min-heap, pomoćnu mapu i najviše
  `M` kandidata, iz kojih se vraća `K <= M` najbolje rangiranih.
- [CountMinSketch](include/stream_hh/count_min_sketch.hpp) implementira
  približno brojanje, ali ne čuva identitete ključeva.
- [UniversalHash](include/stream_hh/universal_hash.hpp) koristi CMS; novi
  modul ne treba ponovo implementirati ili direktno upravljati heš funkcijama.
- [ODLUKE.md](ODLUKE.md) sadrži matematičko obrazloženje i ograničenja.
- Biblioteka `stream_hh`, aplikacija i postojeći testovi već su povezani CMake-om.

CMS interfejs:

```cpp
stream_hh::CountMinSketch cms{42, 257, 5, 256};
// seed, širina w, broj redova d, maksimalna dužina ključa u bajtovima

const auto f = cms.update("192.0.2.1");   // jedno pojavljivanje; vraća novu procjenu
const auto g = cms.estimate("192.0.2.1"); // ista procjena, bez brojanja
const auto n = cms.total_count();     // ukupan broj uspješnih ažuriranja
```

`estimate` ne mijenja stanje. Njegov pozitivan rezultat nije dokaz prisustva:
kolizije mogu povećati procjenu i za ključ koji nikada nije unesen.
CMS nema brisanje, reset, težinska ažuriranja ni Top-K operacije.

## 2. Vlasništvo i jedno ažuriranje po elementu

Preporuka za početak: Heavy Hitters objekt čuva CMS kao svoj član, a aplikacija
za svaki element poziva samo operaciju Heavy Hitters modula. Ta operacija:

1. Poziva `cms.update(key)` tačno jednom i koristi procjenu koju on vraća.
2. Ažurira postojeći kandidat ili odlučuje o prijemu novog kandidata.

Izbjegavati poziv `cms.update` i u aplikaciji i u novom modulu: time bismo
svako pojavljivanje brojali dva puta. Alternativa je vanjski CMS proslijeđen
referencom, ali i tada mora biti jasno ko ga ažurira. Vlasništvo još nije
propisano javnim interfejsom Heavy Hitters klase.

CMS se ažurira za svaki element, čak i kada taj element ne ulazi među kandidate.
Izbacivanje kandidata iz heapa ne briše njegove ranije doprinose CMS brojačima.

## 3. Jednostavna reprezentacija kandidata

Preporučeni početni raspored:

- `vector<Candidate>` kao indeksirani min-heap.
- Kandidat čuva vlastiti `std::string key` i `uint64_t` prioritet.
- `unordered_map<string, size_t>` povezuje ključ s indeksom u heapu.

Sačuvani ključ mora posjedovati podatke: ne čuvati dolazni `string_view`,
jer izvorni string može prestati postojati. `std::string` podržava i nulte
bajtove; ne praviti ključeve preko `strlen` ili drugih C-string pretpostavki.

`std::priority_queue` nema operaciju ažuriranja prioriteta proizvoljnog
elementa. Indeksirani heap omogućava nalaženje kandidata preko mape i
popravku položaja bez linearne pretrage cijelog heapa.

Invarianti koje treba održavati:

- Heap ima najviše `M` elemenata i nema duplih ključeva.
- Za svaki indeks `i` vrijedi `positions[heap[i].key] == i`.
- Mapa sadrži tačno iste ključeve kao heap.
- Roditelj nije veći od djece prema dogovorenom poređenju prioriteta.
- Svaka zamjena dvaju heap elemenata odmah ažurira oba indeksa u mapi.

Kod jediničnih pozitivnih ažuriranja procjena postojećeg kandidata može
samo rasti. Nakon povećanja njegovog prioriteta popravka min-heapa ide
prema djeci (`sift_down`). Novi element na kraju vektora ide prema korijenu
(`sift_up`). Izbor pri jednakim prioritetima treba biti determinističan.

## 4. Najvažnija otvorena odluka: zastarjeli prioriteti

Ažuriranje CMS-a za ključ `x` može povećati i procjenu drugog kandidata `y`
zbog kolizija. Zato prioritet sačuvan u heapu nije nužno njegova trenutna
CMS procjena, čak i kada se `y` nije ponovo pojavio.

Primjer:

```text
Sačuvani prioriteti: A=5, B=6  → korijen je A
Trenutne procjene:   A=20, B=6 → najmanji prema CMS-u je B
```

Indeksirani heap sam ne rješava ovaj problem. Prije implementacije izabrati
i dokumentovati jednu politiku:

| Politika | Prednost | Cijena / ograničenje |
|---|---|---|
| Prioritet osvježavamo kada se kandidat pojavi | Jednostavno i malo održavanje po elementu | Odluka o izbacivanju koristi moguće zastarjele prioritete |
| Prije izbora kandidata za izbacivanje osvježimo sve procjene i obnovimo heap | Minimum odgovara trenutnim CMS procjenama kandidata | Obrada tada zavisi i od `M`, uz novo heširanje svih kandidata |

Prva politika je mogući jednostavan početak, ali mora se eksplicitno prihvatiti
njena dodatna aproksimacija. Druga je pogodnija ako tražimo doslovno najmanju
trenutnu CMS procjenu među kandidatima. Osvježavanje samo ključa koji je stigao
ne garantuje da su ostali prioriteti svježi.

Ovo je otvorena odluka, a ne usvojena implementacija. Ne treba tvrditi da heap
uvijek predstavlja minimum trenutnih CMS procjena ako politika to ne osigurava.

## 5. Prijem kandidata i vraćanje Top-K

Prema arhitekturi, za ključ koji još nije kandidat:

- Ako ima mjesta, dodati ga s procjenom nakon CMS ažuriranja.
- Ako je heap pun, uporediti ga s korijenom prema usaglašenoj politici.
- Ako zamjenjujemo korijen, ukloniti stari ključ iz mape i upisati novi.

Preporuka za jednake procjene: ne izbacivati postojeći kandidat samo zbog
jednakosti. I to pravilo treba usaglasiti i testirati.

Min-heap nije sortirana Top-K lista. Za rezultat je jednostavno napraviti
zaseban snapshot kandidata, osvježiti njihove CMS procjene i sortirati ih
opadajuće, uz determinističan redoslijed jednakih rezultata. Vratiti najviše
`K` elemenata. Snapshot ne smije preurediti stvarni heap i pokvariti indekse.
Ako se procjene upisuju u stvarni heap, mora se obnoviti i heap invariant.

Preporuka za granice: `M >= 1`, `K = 0` daje praznu listu, a `K > M` odbiti.
Ako postoji manje od `K` kandidata, vratiti sve dostupne. Ovo su prijedlozi
ponašanja API-ja koje treba prihvatiti prije implementacije.

Ni sortiranje svježih procjena ne vraća identitete koji nisu među kandidatima.
Rezultat ostaje približna Top-K lista: nisu garantovani globalno tačno
članstvo i redoslijed. CMS garancija za jedan fiksni upit ne dokazuje
automatski garanciju za adaptivno izabranu Top-K listu.

## 6. Greške i ograničenja postojećeg CMS-a

- `w` mora biti prost broj najmanje 257; `d >= 1`.
- Podrazumijevani limit je 256 bajtova, bez skraćivanja i Unicode normalizacije.
- Predug ključ izaziva `length_error`; neispravna konfiguracija
  `invalid_argument`; prekoračen ukupni broj ažuriranja `overflow_error`.
- Predug ključ ili overflow ne mijenjaju CMS. Ne mijenjati kandidate prije
  nego što njegovo ažuriranje uspije.
- Alokacije mogu baciti standardne izuzetke. Uspješan CMS update i neuspjela
  kasnija alokacija kandidata nisu automatski jedna atomska operacija; politiku
  grešaka novog modula treba zasebno definisati.
- `update` i `estimate` imaju `O(d * (n + 1))` vrijeme za ključ od `n` bajtova.
  Trenutni interfejs ih poziva odvojeno; ne zahtijeva promjenu CMS-a za integraciju.
- Seed daje ponovljivost u istom okruženju. Matematičke garancije idealne
  porodice i ograničenja PRNG-a objašnjeni su u `ODLUKE.md`.

## 7. Predloženi redoslijed rada i testovi

1. Usaglasiti vlasništvo, politiku osvježavanja prioriteta i granice API-ja.
2. Implementirati i testirati indeksirani heap i mapu.
3. Povezati ih s postojećim CMS interfejsom.
4. Dodati vraćanje Top-K i kontrolisanu demonstraciju.

Testirati ponovljeni ključ bez duplih kandidata, rast prioriteta, kapacitet
`M = 1`, popunjavanje, zamjenu korijena, jednake procjene i usklađenost mape
nakon zamjena. Provjeriti `K = 0`, `K = M`, nedovoljno kandidata, neispravne
parametre i preduge/binarne ključeve. Posebno napraviti kontrolisane kolizije
koje povećavaju procjenu kandidata koji se nije ponovo pojavio, pa provjeriti
dogovorenu politiku. Provjeriti da poslije `N` ulaznih elemenata CMS ukupan
broj bude `N`, a ne `2N`.

Na malom toku s manje različitih ključeva od `M` provjeriti da nema gubitka
identiteta kandidata. Na većem toku porediti rezultat s egzaktnim brojanjem,
ali ne postavljati bezuslovni zahtjev da približna lista uvijek bude tačna.

Predložene buduće datoteke su `include/stream_hh/heavy_hitters.hpp`,
`src/heavy_hitters.cpp` i `tests/test_heavy_hitters.cpp`. Nisu unaprijed kreirane.
Implementaciju dodati u postojeći `stream_hh` CMake target, a testni program
povezati s tom bibliotekom i registrovati kroz `add_test`, kao postojeće testove.
Testni target uključiti u `project_targets` prije petlje za compiler upozorenja.

Postojeće provjere pokreću se iz korijena projekta:

```powershell
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Nove zavisnosti nisu potrebne za dogovoreni heap, mapu i CMS integraciju.
