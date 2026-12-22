# Odluke i evidencija implementacije

## 1. Obim i podjela rada

Projekt koristi C++20. U ovoj saradnji razvijamo univerzalno heširanje
stringova i Count-Min Sketch; kolegica preuzima Heavy Hitters / Top-K modul.
Prije povezivanja usaglasit ćemo interfejse i pravila ažuriranja prioriteta.
Indeksirani min-heap i zastarjele CMS procjene ostaju teme tog koraka.
Ovaj dokument evidentira implementacijske odluke; arhitekturni pregled je
u [ARCHITECTURE.md](ARCHITECTURE.md).

## 2. Početna infrastruktura

- CMake >= 3.20, C++20, bez compiler ekstenzija i vanjskih C++ zavisnosti.
- `stream_hh` je statička biblioteka; demonstracija i testovi povezuju je
  preko CMake targeta, uz javni include direktorij `include/`.
- `app/` sadrži konzolnu demonstraciju, `src/` implementaciju, a
  `include/stream_hh/` javni interfejs.
- CTest pokreće testove. Provjere u testnom programu ostaju aktivne i u
  Release buildu; ne zavise od `assert` i `NDEBUG`.
- VS Code launch konfiguracija koristi CMake target i postojeći GDB.
  Izgradnja aktivne datoteke pomoću `gcc.exe` zamijenjena je CMake taskom.
- U koraku početne infrastrukture nisu implementirani CMS ni Heavy Hitters.

## 3. Usvojena heš porodica

Usvojena je dot-product konstrukcija modulo prostog broja `w >= 257`.
Podrazumijevani parametri su `w = 257` i maksimalna dužina `L = 256` bajtova.
Oni su konfigurabilni pri konstrukciji objekta, a zatim ostaju nepromijenjeni.
Neispravan modul izaziva `std::invalid_argument`. Duži ključ izaziva
`std::length_error`, bez skraćivanja. `L = 0` dozvoljava samo prazan ključ.
Neuspješna alokacija koristi standardne izuzetke kontejnera/alokatora.

Za string `s` formiramo vektor dužine `L`: svaki njegov bajt pretvaramo u
broj `byte + 1` iz raspona 1–256, dok su preostale pozicije nule. U stvarnom
kodu nema pravljenja tog vektora ni dopunjavanja: obilaze se samo postojeći
bajtovi. Za koeficijente `a_i` računamo:

```text
h(s) = (sum a_i * (unsigned_byte(s[i]) + 1)) mod w
```

Kodiranje je injektivno na dozvoljenom domenu: dodatni nulti bajt kodira se
brojem 1 i zato nije jednak neiskorištenoj poziciji. Prazan ključ daje nulu.
String se tretira kao niz bajtova; nema Unicode normalizacije niti promjene
velikih i malih slova. Za UTF-8 dužina je broj bajtova, ne broj znakova.

### Dokaz univerzalnosti u idealnom modelu

Pretpostavimo nezavisne, ravnomjerno odabrane koeficijente `a_i` iz
`{0, ..., w-1}`. Za dva različita kodirana ključa `x` i `y` postoji pozicija
`j` s različitim koordinatama. Njihova razlika je nenulta modulo `w`, jer
je njena apsolutna vrijednost najviše 256, a `w >= 257`.

Kada fiksiramo sve druge koeficijente, uslov kolizije glasi:

```text
a_j * (x_j - y_j) = -sum_{i != j} a_i * (x_i - y_i)  (mod w)
```

Pošto je `w` prost, nenulta razlika ima inverz. Postoji tačno jedna
odgovarajuća vrijednost `a_j` među `w` ravnomjernih izbora. Prema tome,
za svaki fiksni par različitih dozvoljenih ključeva:

```text
Pr[h(x) = h(y)] = 1/w
```

Vjerovatnoća se odnosi na izbor funkcije, ne na ponovljeno pozivanje već
odabrane funkcije. Kolizije su dozvoljene. Ne tvrdimo strong universality:
na primjer, prazan ključ u ovoj konstrukciji uvijek daje nulu.

### Slučajnost u implementaciji

Konstruktor prima eksplicitan 64-bitni seed. Lokalni `std::mt19937_64`
i `std::uniform_int_distribution<std::uint32_t>` popunjavaju koeficijente.
Nema pristrasnog preslikavanja izlaza generatora izrazom `generator() % w`.
Generator se poslije konstrukcije ne čuva i heširanje nema promjenjivo stanje.

PRNG s konačnim seedom nije izvor matematički nezavisnih koeficijenata.
Dokaz iznad odnosi se na idealnu porodicu, a implementacija predstavlja
njeno pseudorandom ostvarivanje. Ne tvrdimo da nasumičan izbor 64-bitnog
seeda sam po sebi dokazuje tačnu granicu `1/w` za implementirani skup funkcija.
Ovo nije kriptografski hash niti zaštita od adaptivnog napadača.

Isti seed i parametri ponavljaju rezultate u istom okruženju standardne
biblioteke. Algoritam `uniform_int_distribution` ne garantuje istovjetne
rezultate između različitih implementacija standardne biblioteke. Različiti
seedovi ne garantuju različite funkcije ili različit izlaz na nekom ključu.
Za budući CMS treba obrazložiti generisanje parametara zasebnih redova;
kopiranje iste heš funkcije u sve redove nije odgovarajuće.

### Aritmetika, složenost i memorija

Modul i koeficijenti koriste `std::uint32_t`, proizvod i akumulator
`std::uint64_t`. Redukcija se obavlja poslije svakog člana. Prije redukcije
vrijednost je najviše `257 * (w - 1)`, što stane u 64 bita za svaki
podržani 32-bitni modul. Podržavamo platforme s 8-bitnim bajtom, provjereno
pomoću `static_assert`.

- Konstrukcija: `O(L + sqrt(w))`, zbog popunjavanja i provjere prostosti.
- Heširanje ključa od `n` bajtova: `O(n)`, bez dodatne alokacije.
- Koeficijenti: `L * sizeof(uint32_t)` bajtova korisnih podataka po funkciji,
  uz trošak objekta i eventualni dodatni kapacitet vektora.
- Za budućih `d` CMS redova: `O(dL)` memorije za koeficijente.

`w` označava širinu, a `d` broj redova i heš funkcija. Granica `1/w` je
vjerovatnoća kolizije para ključeva, a ne direktna relativna greška CMS-a.
Za standardni izbor parametara CMS-a `epsilon = e/w`; za `w = 257` to je
približno 1,06% ukupne mase toka kao aditivna greška, uz zasebno određenu
pouzdanost preko `d`, u okviru standardnih pretpostavki. Implementacija CMS-a
evidentirana je u odjeljku 7.

## 4. Razmotrene alternative

- Polynomial fingerprint s naknadnim affine hashom koristi manje parametara
  i fleksibilniji `w`, ali opisana kombinacija ima granicu `1/w + L/p`.
- Multilinear konstrukcije s mašinskom aritmetikom podržavaju jake garancije
  za odgovarajuće izlaze veličine stepena dvojke, ali imaju složeniji dokaz.
- Simple tabulation koristi više memorije za tabele po pozicijama.
- `std::hash` i naknadno miješanje sa seedom sami ne dokazuju univerzalnost.

Dot-product je izabran zbog jednostavnosti implementacije i dokaza, uz
prihvaćena ograničenja. Ne tvrdimo optimalnost performansi; benchmark nije rađen.

Izvori:

- [CMU, odjeljak 4.2.3: dot-product method](https://www.cs.cmu.edu/~15451-f24/notes.pdf)
- [Lemire i Kaser: Strongly universal string hashing is fast](https://arxiv.org/abs/1202.4961)
- [Lemire: The universality of iterated hashing over variable-length strings](https://arxiv.org/abs/1008.1715)
- [Cormode i Muthukrishnan: Count-Min Sketch](https://people.cs.umass.edu/~mcgregor/711S18/countmin.pdf)

## 5. Implementirano i provjereno — 12. 11. 2026.

- `include/stream_hh/universal_hash.hpp`: javni interfejs klase `UniversalHash`.
- `src/universal_hash.cpp`: validacija, generisanje koeficijenata i heširanje.
- `tests/test_universal_hash.cpp`: četiri grupe eksplicitnih provjera.
- `app/main.cpp`: primjer heširanja IP identifikatora sa seedom 42.
- CMake: biblioteka, povezivanje aplikacije i CTest target za heširanje.

Testovi pokrivaju podrazumijevane parametre, ponovljivost, prazan ključ,
granice dužine uključujući `L = 0`, neispravne module, sve vrijednosti bajta,
nulte bajtove na različitim pozicijama i velike module do 4.294.967.291.
Očekivanja koriste kontrolisane ključeve i rekonstruisane koeficijente;
testovi nisu dokaz univerzalnosti niti statistički benchmark.

Provjereno na Windowsu, GCC 13.2.0, CMake 3.29.2 i Ninja 1.12.0:

```text
Debug konfiguracija i build: uspješni, bez compiler upozorenja
CTest: demo_smoke i universal_hash — 2/2 prošla
Release konfiguracija i build: uspješni, bez compiler upozorenja
Release CTest: demo_smoke i universal_hash — 2/2 prošla
Demonstracija: width=257, column=62 za ključ 192.0.2.1 i seed 42
```

MSVC nije provjeren. Korisnik je prihvatio ovu komponentu i naknadno
odobrio implementaciju CMS-a opisanu u odjeljku 7.

## 6. IntelliSense include konfiguracija — 12. 11. 2026.

Prijavljena je greška providera pri otvaranju `stream_hh/universal_hash.hpp`
u `app/main.cpp`. Header postoji, a CMake compile komanda i File API model
za aplikaciju već sadrže ispravnu putanju `include/`. Zato nedostajuća
putanja u buildu nije uzrok; zastarjelo stanje providera je vjerovatno
objašnjenje, ali nije direktno potvrđeno pregledom editora.

VS Code sada za IntelliSense direktno koristi CMake-ov
`build/compile_commands.json`, uz eksplicitno uključeno njegovo generisanje
u `cmake.configureSettings` i prazan `C_Cpp.default.configurationProvider`.
Time compiler, standard i include putanje dolaze iz iste komande kao build,
bez ručne duplikacije include liste. CMake Tools ostaje za build i launch.
Ovaj pristup je prilagođen našem Ninja generatoru; izvoz compile komandi
nije podržan za svaki CMake generator, npr. Visual Studio.

Nije korišten computer use niti potvrđeno nestajanje oznake u editoru.
Ako zadrži staru oznaku, upute za reset IntelliSense baze i reload prozora
nalaze se u README-u.

## 7. Count-Min Sketch — 12. 11. 2026.

### Odobreni interfejs i obim

Dodana je klasa `CountMinSketch`, koja prima `seed`, `width = 257`,
`depth = 5` i `max_key_length = 256`. Dimenzije se zadaju direktno.
Razmotrena je konstrukcija iz `epsilon` i `delta`, ali je korisnik odlučio
da je ne uvodimo radi jednostavnosti. Nema `from_accuracy` funkcije.

- `update(key)` dodaje jedno pojavljivanje; nema težinskih ni negativnih ažuriranja.
- `estimate(key) const` vraća minimum odgovarajućih brojača.
- `width()`, `depth()` i `total_count()` daju konfiguraciju i veličinu toka.
- CMS ne čuva ključeve, nema mapu kandidata ni Top-K operacije.
- Izostavljeni su merge, vremenski prozori i paralelizacija.

### Raspored i izbor funkcija

Matrica se čuva u jednom `vector<uint64_t>`, red po red. Pozicija je
`row * width + column`. Time imamo kontinuiranu memoriju i jednu alokaciju
za brojače, bez zasebnog vektora po redu. Ovo pojednostavljuje reprezentaciju;
ne tvrdimo izmjereno ubrzanje zbog lokalnosti. Pri jednom ažuriranju pristupa
se samo jednoj koloni po redu i ti brojači uglavnom nisu susjedni.

`vector<UniversalHash>` ima jednu funkciju po redu. Lokalni `mt19937_64`
inicijalizovan CMS seedom daje naredni 64-bitni seed za svaku funkciju.
CMS ne čuva seed ni generator. Ne kopiramo istu funkciju u svaki red.
Ovaj postupak je ponovljiv pseudorandom izbor; različit izbor seedova nije
dokaz matematičke nezavisnosti, a moguća ponavljanja se ne zabranjuju.
Teorijske granice pouzdanosti ostaju uslovljene idealnim nezavisnim izborom
funkcija i tokom nezavisnim od njihovog slučajnog izbora.

Dubina se čita iz broja funkcija. Limit ključa provjerava sama heš funkcija;
sve funkcije konstruisane su s istim limitom. Parametar
`max_key_length` zato nije dodatno dupliciran kao CMS član. Konstruisani
CMS uvijek ima barem jedan red.

### Ispravnost, granice i izuzeci

Pri svakom uspješnom ažuriranju povećavamo tačno jedan brojač svakog reda
i jednom `total_count_`. Svaki brojač zato zadovoljava:

```text
0 <= counter <= total_count
sum(brojači jednog reda) = total_count
```

Svako pojavljivanje ključa povećava njegove brojače, dok druga pojavljivanja
mogu samo dodati kolizioni šum. Minimum zato ne potcjenjuje stvarnu
frekvenciju. Odsutan ključ može imati pozitivnu procjenu. To je očekivano
ponašanje CMS-a, a ne dokaz da je ključ viđen.

- Nulta dubina i neispravna širina izazivaju `invalid_argument`.
- Prije množenja dimenzija provjeravamo `depth <= counters.max_size() / width`.
  Prevelika matrica izaziva `length_error` prije alokacije brojača.
- Prostost širine dodatno provjerava postojeći konstruktor `UniversalHash`.
- Standardni kontejneri/alokator mogu prijaviti `length_error` ili `bad_alloc`
  za neprihvatljive zahtjeve memorije. Ne uvodimo proizvoljan limit memorije.
- Predug ključ izaziva `length_error` u prvom hash pozivu, prije prvog upisa.
- Kada `total_count` dostigne `uint64_t` maksimum, naredni `update` izaziva
  `overflow_error` prije upisa. Pošto je svaki brojač najviše jednak ukupnom
  broju, ova provjera štiti i sve brojače od overflowa.
- Hash pozivi za dozvoljen ključ ne alociraju i ne bacaju izuzetke zbog
  dužine. Odbijeni predugi ključ ili overflow zato ne ostavljaju djelimično
  ažuriranu matricu.

Samo negativna tvrdnja nije test tačnosti: CMS ne treba vraćati tačan
rezultat za svaki tok. Probabilistička gornja granica nije bezuslovni uslov
koji svaki testni tok mora zadovoljiti.

### Složenost

Za ključ dužine `n`, `update` i `estimate` imaju složenost `O(d * (n + 1))`,
odnosno `O(d*n)` za neprazne ključeve. Za prazan ključ i dalje obilazimo
`d` redova. Nema dodatnih alokacija tokom tih operacija.

Konstrukcija ima složenost `O(d*w + d*L + d*sqrt(w))`, uključujući nule u
matrici i postojeću provjeru prostosti pri konstrukciji svake heš funkcije.
Memorija je `O(d*w + d*L)`.

Za podrazumijevane parametre, korisni podaci brojača zauzimaju
`5 * 257 * 8 = 10.280` bajtova, a koeficijenti
`5 * 256 * 4 = 5.120` bajtova. To nije ukupna precizna potrošnja objekta:
postoje i objekti vektora, objekti funkcija, kapaciteti i alokatorski trošak.

### Dodane datoteke i provjere

- `include/stream_hh/count_min_sketch.hpp`: javni interfejs i privatno stanje.
- `src/count_min_sketch.cpp`: konstrukcija, operacije i zaštite.
- `tests/test_count_min_sketch.cpp`: pet grupa provjera, zaseban CTest test.
- CMake uključuje CMS u postojeću biblioteku i gradi testni executable.
- Demonstracija obrađuje šest IP identifikatora i ispisuje procjene 3, 2 i 1.
  Postojeći primjer heširanja zadržava ključ `192.0.2.0`; ispis je usklađen
  da prikazuje isti ključ koji se stvarno hešira.

Testovi pokrivaju prazan CMS, tačno brojanje jednog ključa, dimenzije,
granice dužine, nepromijenjeno stanje nakon greške, prazne i binarne ključeve,
ponovljivost i namjerno pronađenu koliziju. Kolizija se nalazi među `w+1`
različitih ključeva u jednom redu, pa test ne zavisi od slučajnog očekivanja
da će kolizija nastati.

Referentni model koristi zasebnu mapu kolona po redu, umjesto ravnog
vektora, i poredi minimum sa stvarnim CMS rezultatom. Testni tok ima 912
ažuriranja i 304 različita ključa; poredi se i s egzaktnim frekvencijama.
Provjerava se da nema potcjenjivanja i da procjene ne prelaze ukupan broj.

Overflow veličine matrice i granica kapaciteta vektora izvršno su testirani.
Grana overflowa ukupnog broja nije izvršno dosegnuta: to bi zahtijevalo
`2^64` ažuriranja kroz odobreni API. Provjera je obrazložena invariantom
brojača, bez dodavanja testnih pristupa privatnom stanju ili težinskih
ažuriranja samo zbog testiranja.

Provjereno na Windowsu s GCC 13.2.0 i Ninja generatorom:

```text
Debug build: uspješan, bez compiler upozorenja
Debug CTest: demo_smoke, universal_hash, count_min_sketch — 3/3 prošla
Release build: uspješan, bez compiler upozorenja
Release CTest: demo_smoke, universal_hash, count_min_sketch — 3/3 prošla
Demonstracija: total_count=6, procjene 3, 2, 1
```

MSVC nije provjeren. Heavy Hitters ostaje odgovornost kolegice; prije
povezivanja treba usaglasiti vlasništvo nad CMS-om kako bi svaki element
izazvao tačno jedno ažuriranje. Za naredni korak čeka se pregled ove komponente.

### Pojednostavljenje validacije nakon pregleda

Uklonjena je provjera `width < 257` iz CMS-a. CMS sada provjerava samo
`width == 0`, jer mu je nenulta širina potrebna za sigurno dijeljenje pri
provjeri dimenzija. Najmanju dozvoljenu širinu i prostost provjerava
`UniversalHash`. Poslije provjere dubine, nulte širine i veličine matrice,
sve heš funkcije konstruišu se jednom petljom od reda 0.

Korisnik je odbacio posebno izdvajanje `first_hash` kao manje intuitivno.
Nema dodatnog premještanja prve funkcije ni alokacije njenih koeficijenata
prije provjere dimenzija. Redoslijed seedova i rezultati ostaju isti.

Uklonjena je i dodatna provjera dužine iz `update`. Prvi hash poziv već
provjerava dužinu prije prvog upisa; ostali redovi imaju identičan limit.
Provjere dubine, kapaciteta matrice i overflowa ukupnog broja ostaju u CMS-u.

Prostost se i dalje provjerava pri konstrukciji svake funkcije. Trenutno
nije planirana dodatna samostalna upotreba heširanja izvan demonstracije
i testova. Razlog zadržavanja provjere je lokalno održavanje matematičkog
preduslova klase `UniversalHash`, bez oslanjanja na pozivaoca. To je odluka
o odgovornosti klase, a ne tvrdnja da je buduća samostalna upotreba potrebna.
Prihvatamo ponovljenu provjeru pri konstrukciji nekoliko redova kako ne
bismo uvodili dodatne interfejse ili neprovjeren javni konstruktor.

## 8. Heavy Hitters / Top-K — 5. 12. 2026.

Modul je implementirala kolegica prema [vodiču](HEAVY_HITTERS_VODIC.md).
Dodane su datoteke `include/stream_hh/heavy_hitters.hpp`,
`src/heavy_hitters.cpp` i `tests/test_heavy_hitters.cpp`, uz CMake test
`heavy_hitters`. Ovaj odjeljak evidentira odluke koje su u kodu donesene
za otvorena pitanja iz vodiča.

### Vlasništvo nad CMS-om

`HeavyHitters` sadrži `CountMinSketch` kao član i jedini ga ažurira.
Aplikacija za svaki element poziva samo `process(key)`, koji poziva
`cms.update` tačno jednom. Poslije `N` uspješno obrađenih elemenata
`total_count` je `N`, a ne `2N`. CMS je dostupan izvana samo za čitanje.

### Indeksirani min-heap

`CandidateHeap` čuva najviše `M` kandidata (`M >= 1`, zadaje se u
konstruktoru) u `vector<Candidate>`, gdje kandidat ima vlastiti
`std::string` ključ i `uint64_t` prioritet. Vektor predstavlja binarno
stablo preko indeksa: djeca od `i` su `2i+1` i `2i+2`, a roditelj
`(i-1)/2`. Mapa `unordered_map<string, size_t>` čuva poziciju svakog
ključa u vektoru, pa se kandidat nalazi bez linearne pretrage.

- Poredak: manji prioritet je manji; kod jednakih prioriteta manji je
  leksikografski manji ključ. Korijen je najslabiji kandidat, a heap je
  deterministički za isti tok.
- `insert` dodaje na kraj i radi `sift_up`. Ako upis u mapu ne uspije,
  element se uklanja iz vektora.
- `increase_priority` dozvoljava samo rast i radi samo `sift_down`:
  veći prioritet ne može narušiti odnos s roditeljem.
- `replace_min` zamjenjuje korijen i radi `sift_down`. Sama metoda ne
  poredi prioritete; uslov prijema provjerava `HeavyHitters`.
- Svaka zamjena prolazi kroz `swap_nodes`, koji odmah ažurira oba indeksa
  u mapi. `check_invariants` provjerava veličinu, mapu i heap svojstvo.

`std::priority_queue` nije korišten jer nema ažuriranje prioriteta
proizvoljnog elementa.

### Pravilo obrade elementa

`process(key)`: `cms.update(key)`, zatim `estimate = cms.estimate(key)`.
Od odjeljka 13 procjenu vraća sam update: `estimate = cms.update(key)`.

1. Ključ je kandidat: prioritet postaje `estimate`. Kod jediničnih
   ažuriranja CMS procjena ne opada, pa je to uvijek povećanje ili jednakost.
2. Ključ nije kandidat, heap nije pun: dodaje se s prioritetom `estimate`.
3. Heap je pun: korijen se zamjenjuje samo ako je `estimate` strogo veći
   od prioriteta korijena. Pri jednakosti ostaje postojeći kandidat.
   Inače je ključ zabilježen samo u CMS-u.

Novi kandidat ulazi s procjenom koja uključuje i njegova ranija
pojavljivanja, jer ih je CMS već prebrojao. Ako `cms.update` baci izuzetak
(predug ključ, overflow), kandidati ostaju nepromijenjeni.

### Zastarjeli prioriteti: usvojena politika 1

Prioritet kandidata osvježava se samo kada stigne baš taj ključ. Ažuriranje
drugog ključa može kolizijom povećati CMS procjenu kandidata, a da se to ne
upiše u heap. Zato korijen nije nužno kandidat s najmanjom trenutnom CMS
procjenom i odluka o izbacivanju je dodatno približna. Prihvaćena je
jednostavnost: obrada elementa ne zavisi od `M`, osim kroz `O(log M)`
operacije heapa. Ne tvrdimo da heap predstavlja minimum trenutnih procjena.

### Vraćanje Top-K

`K` se ne čuva u objektu; zadaje se pri pozivu `top_k(k)`. Uslovi su
`k = 0` daje praznu listu, a `k > M` izaziva `invalid_argument`.
`top_k` kopira kandidate, za svakog ponovo računa CMS procjenu, sortira
opadajuće po procjeni i rastuće po ključu, te vraća najviše `k` elemenata.
Heap se ne mijenja. Svježe procjene ne vraćaju ranije izbačene ključeve:
rezultat je približna Top-K lista bez garancije tačnog članstva i redoslijeda.

### Složenost i memorija

Za ključ dužine `n`: `process` ima `O(d*(n+1) + log M)` uz očekivano
vrijeme operacija mape; `top_k` ima `O(M*d*L + M log M)`. Kandidati
zauzimaju prostor ograničen sa `M` i dužinom ključeva (vektor, mapa i dvije
kopije svakog ključa), uz trošak kontejnera.

### Testovi

Testovi pokrivaju ponovljeni ključ bez duplikata, `total_count == N`,
`M = 1`, zamjenu korijena, jednake procjene, granice `k = 0`, `k = M` i
`k > M`, nepromijenjen heap poslije `top_k`, predug ključ, neispravnu
konstrukciju i sve izuzetke heapa. Nasumični test izvodi 20.000 operacija
nad heapom i nakon svake ga poredi sa `std::map` modelom.

Nekoliko testova pretpostavlja da za seed 42 nema kolizija među korištenim
ključevima; `test_equal_estimates` to eksplicitno provjerava.
Testovi zastarjelog prioriteta i kasnog popularnog ključa opisani su u
odjeljku 10.

### Otvoreno nakon pregleda

Sigurnost `replace_min` na izuzetke riješena je u odjeljku 10.
Testovi zastarjelih prioriteta i kasnog popularnog ključa dodani su u
odjeljku 10.

- `contains` i `increase_priority` alociraju `std::string` pri svakom
  traženju; jedno traženje u mapi ili heterogeni lookup iz C++20 to bi
  izbjegao. Odgođeno do mjerenja brzine (odjeljak 10). Riješeno u
  odjeljku 13 (A2).

## 9. Interaktivna demonstracija — 11. 12. 2026.

`app/main.cpp` je zamijenjen interaktivnim programom koji koristi
`HeavyHitters`. Raniji ispis heširanja i CMS-a uklonjen je; te komponente
pokrivaju njihovi testovi.

- Na početku se traži samo `K`, cijeli broj od 1 do 1.000.000. Neispravan
  unos se ponovo traži.
- Ostali parametri su konstante na vrhu `main.cpp`, za ručnu izmjenu:
  `M = 4K`, seed 42, `w = 257`, `d = 5`, limit ključa 256 bajtova.
- Program zatim u petlji čita jednu IP adresu po liniji, poziva `process`,
  ispisuje CMS procjenu za tu adresu i trenutnu Top-K listu.
- Petlja traje do kraja ulaza (Ctrl+Z pa Enter na Windowsu, Ctrl+D na
  Linuxu). Na kraju se ispisuje broj obrađenih elemenata.
- Razmaci i `\r` s krajeva linije se uklanjaju, prazne linije se
  preskaču. Adresa se ne validira niti normalizuje: biblioteka ključ tretira
  kao niz bajtova, pa `010.0.0.1` i `10.0.0.1` ostaju različiti ključevi.
- Odbijen unos (npr. duži od 256 bajtova) ispisuje poruku, a CMS i
  kandidati ostaju nepromijenjeni.

Ručno provjereno na Windowsu, GCC 13.2.0, CMake 3.29.2, Ninja 1.12.0,
Debug build bez compiler upozorenja, ulazom `0`, `abc`, `2`, zatim
`192.0.2.1`, `192.0.2.2`, prazna linija, `192.0.2.1`, `  10.0.0.1  `,
`192.0.2.1`, `10.0.0.1`. Završna lista je `192.0.2.1  3`, `10.0.0.1  2`,
uz `Obradjeno elemenata: 6`. Kod jednakih procjena `10.0.0.1` je ispred
`192.0.2.2`, prema pravilu za jednake procjene.

Test `demo_smoke` sada traži novi početni ispis
`stream-heavy-hitters: interaktivni Top-K`. Pod CTest-om program dobija
kraj ulaza i normalno završava. Debug CTest: `demo_smoke`,
`universal_hash`, `count_min_sketch`, `heavy_hitters` — 4/4 prošla.

## 10. Cjelina A: tehnički dug i testovi — 18. 12. 2026.

Izmjene su u modulu kolegice; ona ih pregleda i prihvata na primopredaji.

### Sigurnost `replace_min` na izuzetke

`replace_min` je ranije brisao stari ključ iz mape prije kopiranja novog
ključa, pa bi neuspjela alokacija narušila usklađenost mape i vektora.
Sada ima strong exception guarantee: (1) pravi privremeni `Candidate` s
novim ključem, (2) umeće novi ključ u mapu s indeksom 0, (3) briše stari
ključ korijena iz mape, (4) premješta privremeni kandidat u `heap_[0]`,
(5) radi `sift_down(0)`. Samo koraci 1 i 2 alociraju; oba se izvode prije
prve izmjene stanja, a neuspjelo umetanje jednog elementa u
`unordered_map` po standardu nema efekta. Koraci 3–5 ne bacaju: brisanje
i poređenje `std::string` ključeva ne bacaju, move-dodjela stringa ne
alocira, a `sift_down` mijenja samo indekse ključeva koji već postoje u
mapi. Između koraka 2 i 3 mapa ima jedan ključ više od vektora, ali tada
je niko ne čita. Korak 3 je ispravan jer provjera na početku metode
garantuje da je novi ključ različit od starog. Isti princip već koristi
`insert`. Javni interfejs i ponašanje u normalnom slučaju nisu promijenjeni.

`static_assert(std::is_nothrow_move_assignable_v<Candidate>)` pri
kompajliranju provjerava pretpostavku koraka 4. Ako bi `Candidate` dobio
korisnički destruktor ili kopiranje, premještanje bi se tiho pretvorilo u
kopiju koja može baciti izuzetak; tada build pada.

Neuspjela alokacija nije izvršno testirana, dosljedno odluci za overflow
`total_count` u odjeljku 7: izazivanje `bad_alloc` zahtijevalo bi
prilagođeni alokator i izmjenu tipova u heapu samo zbog testa. Ispravnost
je obrazložena redoslijedom koraka, a postojeći nasumični test protiv
`std::map` modela potvrđuje da normalno ponašanje nije promijenjeno.

### Jedno traženje u mapi: odgođeno

`process` poziva `contains`, pa `increase_priority`: dva traženja i dvije
alokacije `std::string` za najčešći slučaj. Ovo je čista optimizacija
brzine, pa se radi tek nakon prvog mjerenja propusnosti, da bi rezultat
„prije/poslije" bio izmjeren. Način izmjene (interno `find` ili
heterogeni lookup) dogovara se s kolegicom. Urađeno u odjeljku 13.

### Test zastarjelog prioriteta

`test_stale_priority` pokazuje da zastarjeli prioritet iz politike 1
stvarno postoji. Uz `d = 1` rekonstruiše se heš reda 0 (prvi izlaz
`mt19937_64{42}`) i među 258 ključeva nalazi par s istom kolonom
(`key-10` i `key-25`, kolona 66). Poslije jednog `x` i pet `y`, sačuvani
prioritet od `x` ostaje 1, dok su `cms().estimate(x)` i procjena u `top_k`
jednaki 6. Test namjerno zavisi od načina izvođenja seedova redova u CMS-u.

Test ne razlikuje politiku 1 od politike 2: heap u testu nije pun, pa
nema odluke o izbacivanju, a politika 2 osvježava prioritete samo prije
izbacivanja. Razlika između politika mjeri se eksperimentom.

### Test kasnog popularnog ključa

`test_late_popular_key`: uz `M = 4` i kandidate a, b, c, d s prioritetom 3
(bez kolizija za seed 42, eksplicitno provjereno), novi ključ `x` je
odbijen pri procjenama 1, 2 i 3, a pri četvrtom pojavljivanju (procjena 4)
ulazi i izbacuje `a`, korijen po pravilu za jednake prioritete. `x` ulazi
iako je tri puta odbijen jer CMS broji i odbijena pojavljivanja, pa kasni
dolazak popularnog ključa sam po sebi ne sprječava njegov prijem.

Stvarna slabost politike 1 i heurističkog prijema (malo `w`, dug tok,
rijetki ključevi s napuhanim procjenama koji izbacuju kandidate s granice)
nije predmet jediničnog testa; mjeri se eksperimentima s omjerom `M/K` i
nepovoljnim redoslijedom.

### Komentar u demonstraciji

Komentar uz `candidates_per_k` u `app/main.cpp` pogrešno je navodio
preporuku iz CLAUDE.md. Sada kaže da je `M = 4K` početni izbor koji
obrazlaže eksperiment s omjerom `M/K`.

### Provjera

Windows, GCC 13.2.0, CMake 3.29.2, Ninja 1.12.0:

```text
Debug build: uspješan, bez compiler upozorenja
Debug CTest: demo_smoke, universal_hash, count_min_sketch, heavy_hitters — 4/4 prošla
Release build: uspješan, bez compiler upozorenja
Release CTest: demo_smoke, universal_hash, count_min_sketch, heavy_hitters — 4/4 prošla
```

## 11. Cjelina B: evaluacijski program — 20. 12. 2026.

Program `stream_hh_eval` (`evaluation/`) mjeri tačnost i brzinu na toku iz
datoteke. Egzaktna mapa frekvencija postoji samo u njemu, nikad u biblioteci.
Metrike su odvojene od čitanja i ispisa, pa se testiraju na ručno
izračunatim primjerima, bez CMS-a i slučajnosti.

### Definicije metrika

`f(x)` je tačna frekvencija, `g(x)` CMS procjena, `N` dužina toka, a `n`
broj različitih viđenih ključeva. Neka je `K' = min(K, n)`, a `f_K`
frekvencija na mjestu `K'` kada se frekvencije sortiraju opadajuće.

- **Apsolutna greška** je `g(x) - f(x)`. Prosjek i maksimum se računaju po
  različitim ključevima, pa svaki ključ ima istu težinu.
- **Prekoračenje granice** je broj ključeva s greškom većom od `epsilon * N`,
  gdje je `epsilon = e / w`.
- **Relativna greška** je `(g(x) - f(x)) / f(x)`, samo za teške ključeve, tj.
  one s `f(x) >= f_K`. Zbog jednakih frekvencija može ih biti više od `K`.
- **Recall@K** je udio pronađenih Top-K ključeva, uz pravilo u nastavku.
- **Oracle Recall@K** je isti recall za listu dobijenu rangiranjem svih
  viđenih ključeva po CMS procjeni. Njegova razlika u odnosu na Recall@K
  pokazuje neto uticaj ograničenog heapa i može biti i negativna.

U idealnom modelu, za fiksan ključ vrijedi `Pr[greška > epsilon * N] <= delta`,
gdje je `delta = e^(-d)`. Zato je i očekivani udio takvih ključeva najviše
`delta`. Jedno pokretanje je jedan izbor heš funkcija i može prekoračiti tu
vrijednost; s `delta` se poredi prosjek preko više seedova.

### Jednake frekvencije kod Recall@K

Kada više ključeva ima frekvenciju `f_K`, tačna Top-K lista nije
jedinstvena. `G` su ključevi s `f > f_K`, `E` oni s `f = f_K`, a `R`
vraćena lista:

```text
hits = |R ∩ G| + min(|R ∩ E|, K' - |G|)
Recall@K = hits / K'
```

To je najveće poklapanje s nekom ispravnom Top-K listom. Za frekvencije
a=10, b=c=d=5 i `K = 2`, lista {a, c} ima recall 1, a lista {c, d} 0,5, jer
svaka ispravna lista sadrži `a`. Razbijanje jednakosti po imenu ključa je
odbačeno jer bi rezultat zavisio od imena, a uslov `f >= f_K` bez
ograničenja jer bi listi {c, d} dao recall 1.

Preciznost se ne računa posebno: zbog `M >= K` vraćena lista uvijek ima
`K'` ključeva, pa je preciznost jednaka recallu.

### Memorija

Vrijednosti su izračunate formulama, a ne izmjerene:

- CMS: `8*d*w + 4*d*L` bajtova;
- kandidati: dvije kopije ključa i 16 bajtova po kandidatu;
- egzaktno brojanje: ključ i 8 bajtova po različitom ključu.

Posljednje dvije su donje granice, bez troška `std::string` objekata, mape i
alokatora. CMS se s egzaktnim brojanjem poredi zajedno s kandidatima.

### Mjerenje brzine

Tok se prvo učita u memoriju, a mjeri se samo petlja `process`, bez diska i
egzaktne mape. Svako ponavljanje počinje s novim `HeavyHitters` objektom,
čija konstrukcija nije u mjerenju. Prijavljuje se medijana jer je otporna na
pojedinačne smetnje sistema. `top_k` se mjeri odvojeno. Vrsta builda se
upisuje u CSV; za zaključke se koristi samo Release.

### Ulaz i CSV

- Ulaz je tekst s jednim ključem po liniji. Uklanja se samo `\r` s kraja
  linije, prazne linije se preskaču, a predug ključ prekida program.
- Širina koja nije prost broj se odbija uz prijedlog prvog većeg prostog
  broja. Program je ne mijenja sam, da parametar mjerenja uvijek bude onaj
  koji je korisnik zadao.
- Red se upisuje tek poslije uspješnog mjerenja. Postojeći CSV s drugačijim
  zaglavljem se odbija.
- Kolone su opisane u [results/README.md](results/README.md).

### Provjera

Windows, GCC 13.2.0, CMake 3.29.2, Ninja 1.12.0:

```text
Debug build: uspješan, bez compiler upozorenja
Debug CTest: 7/7 prošlo
Release build: uspješan, bez compiler upozorenja
Release CTest: 7/7 prošlo
```

Novi testovi su `eval_metrics`, `eval_smoke` i `eval_speed_smoke`. Ručno je
provjereno: ponovljeno mjerenje tačnosti daje isti CSV red, ulaz s Windows
krajevima linija se čita ispravno, a neispravni argumenti, predug ključ,
prazan ulaz i tuđe CSV zaglavlje se odbijaju.

Eksperimenti još nisu rađeni; ovdje nema rezultata o kvalitetu algoritma.

## 12. Cjelina C: generator podataka — 20. 12. 2026.

`stream_hh_generate` izvlači `N` ključeva pomoću `std::discrete_distribution`
s težinama `1 / r^s`. Ključ se zove `key-<rang>`. Broj različitih ključeva u
toku može biti manji od broja mogućih, jer rijetki ključevi ne moraju biti
izvučeni. Seed toka je odvojen od seeda heš funkcija, jer teorija CMS-a
pretpostavlja tok nezavisan od njihovog izbora. Isti seed daje isti tok samo
u istom okruženju standardne biblioteke.

### Redoslijed toka

`heavy_first` i `heavy_last` premještaju ključeve ranga 1–10, a redoslijed
unutar obje grupe ostaje isti. Frekvencije se ne mijenjaju, pa su CMS
brojači, greške i oracle recall na kraju toka jednaki za sva tri redoslijeda.
Razlika u Recall@K zato dolazi samo od heapa.

`heavy_first` je dodan uz prvobitno planirani kasni dolazak. Kasni popularni
ključ može ući u heap jer CMS broji i odbijena pojavljivanja. Rani ključ koji
se više ne pojavljuje zadržava zastarjeli prioritet (politika 1), pa ga može
izbaciti rjeđi ključ s napuhanom procjenom.

### Provjera

Windows, GCC 13.2.0, CMake 3.29.2, Ninja 1.12.0. Debug i Release build bez
upozorenja, CTest 8/8. Za `N = 1.000.000`, 100.000 mogućih ključeva i seed 1:

| s | prvi ključ: formula / izmjereno | prvih 10: formula / izmjereno |
|---|---|---|
| 0,5 | 0,16 % / 0,16 % | 0,80 % / 0,82 % |
| 1 | 8,27 % / 8,25 % | 24,23 % / 24,25 % |
| 1,5 | 38,37 % / 38,35 % | 76,57 % / 76,59 % |

Za `s = 1` su greške i oracle recall bili identični za sva tri redoslijeda.
Ovo je provjera generatora, a ne rezultat eksperimenta.

## 13. Cjelina D: eksperimenti, A2 i jedno heširanje — 22. 12. 2026.

Pitanja, hipoteze, tačne komande, rezultati i tumačenje svakog
eksperimenta su u [results/EKSPERIMENTI.md](results/EKSPERIMENTI.md).
Hipoteze su zapisane prije mjerenja i poslije nisu mijenjane.

### Način mjerenja

- Eksperimenti tačnosti (E1–E5, E2) koriste 10 seedova heš funkcija (1–10)
  na istom toku, jer su garancije CMS-a date preko slučajnog izbora heš
  funkcija, a jedno pokretanje je samo jedan uzorak. Prijavljuju se
  prosjek, minimum i maksimum po seedovima. E6 se računa formulama, a E7
  koristi jedan seed i medijanu 5 ponavljanja.
- E1 je podijeljen na E1a (širina uz `d = 5`) i E1b (dubina uz `w = 257`),
  jer uz `d = 5` broj ključeva preko granice `epsilon * N` je skoro uvijek
  0 i o vjerovatnoći `delta` govori malo.
- Osnovni tok je Zipf, `N = 1.000.000`, 100.000 mogućih ključeva, `s = 1`,
  seed toka 1 (80.828 različitih ključeva), uz `K = 10` i `M = 40`.
- CSV sadrži sirove redove, jedan po pokretanju. Prosjeci se računaju
  komandom zapisanom u bilješci, uz svaki eksperiment.

Okruženje: AMD Ryzen 5 5625U (6 jezgara, L2 512 KB po jezgri, L3 16 MB),
16 GB RAM, Windows 11, GCC 13.2.0 (MinGW-W64, ucrt), CMake 3.29.2, Ninja
1.12.0, Release build `-O3 -DNDEBUG`, režim napajanja „Best performance".

### Glavni nalazi

- Prosječna greška je u svim mjerenjima ispod `N / w` i pada brže od
  `1 / w`: s 1764,9 za `w = 257` na 58,0 za `w = 4099`.
- Dubina smanjuje broj ključeva s velikom greškom: s 3251,1 za `d = 1` na 0
  za `d = 5`. Recall raste s 0,10 na 0,99.
- Uz istu memoriju CMS-a najbolji su `d = 3` do `5`; `d = 1` daje recall
  0,1.
- Što je raspodjela neravnomjernija, to je Top-K lakši: recall je 0,74 za
  `s = 0,5`, a 1 za `s >= 1,25`.
- Veći `M` ne pomaže na nasumičnom redoslijedu, ali pomaže kada teški
  ključevi dođu na početku toka (E5: 0,87 za `M = 10`, 0,99 za `M = 40`).
  Zato ostaje `M = 4K`.
- Uz osnovni tok (100.000 mogućih ključeva) CMS i kandidati zauzimaju
  82,51 puta manje memorije od donje granice egzaktnog brojanja; uz
  1.000.000 mogućih ključeva 230,95 puta manje, a uz 1000 ključeva
  egzaktno brojanje je manje (odnos 0,90).
- Prije izmjena obrada je trajala 177 ns po elementu, a heširanje je bilo
  najskuplji dio.

### A2: jedno traženje u mapi kandidata

`positions_` koristi transparentni heš `KeyHash` (`is_transparent`,
heširanje preko `std::string_view`) i `std::equal_to<>`, pa `find` i
`contains` traže ključ bez pravljenja `std::string` kopije. Nova metoda
`try_increase_priority` za nepostojeći ključ vraća `false` i ništa ne
mijenja; `increase_priority` je sada omotač koji u tom slučaju baca
`out_of_range`, kao i ranije. `process` zato za postojećeg kandidata
traži ključ jednom umjesto dva puta. Izmjerena ušteda je oko 2 %; dio
toga može biti razlika između sesija mjerenja, pa je to gornja procjena.

### `update` vraća procjenu

`CountMinSketch::update` vraća minimum povećanih brojača, jednak
`estimate(key)` odmah poslije. To je isti broj jer `estimate` čita iste
brojače u istim kolonama. `process` ga koristi umjesto zasebnog poziva
`estimate`, pa ključ hešira `d` puta umjesto `2d`. `estimate` ostaje
zasebna metoda za upit bez brojanja. Garancija na izuzetke nije
promijenjena: overflow i predug ključ se otkrivaju prije prvog upisa.
Povratna vrijednost nema `[[nodiscard]]`, jer je ignorisanje ispravno kada
se samo broji.

Ušteda je 12–15 ns po redu CMS-a, tj. cijena jednog heširanja. Osnovna
postavka je oko 37 % brža. Zajedno s A2: 177 → 108 ns po elementu, odnosno
5,6 → 9,2 miliona elemenata u sekundi.

### Provjera

Debug i Release build bez upozorenja, CTest 8/8. Novi testovi su
`test_try_increase_priority` i `test_update_returns_estimate` (vraćena
vrijednost se poredi s `estimate` poslije svakog od 3.000 povećanja, uz
kolizije). Poslije svake od dvije izmjene E5 je ponovljen (120 pokretanja)
i CSV je bio identičan `e5_order.csv`, pa izmjene ne mijenjaju rezultate.
