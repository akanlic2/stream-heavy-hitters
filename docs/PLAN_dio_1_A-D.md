# Plan nastavka projekta — dio 1 (A–D): implementacija, podaci i eksperimenti

Projekt: Detekcija učestalih elemenata u strujanju podataka primjenom Count-Min Sketch strukture i univerzalnog heširanja (NAiSP, laboratorijske vježbe)
Finalni rok predaje: **6. 1. 2027.**
Odgovornost za ovaj dio: implementacijski lanac A → B → C → D. Kolegica od 24. 12. preuzima E, F i G (vidi `PLAN_dio_2_E-G.md`).

## Zašto je ovaj dio važan

Algoritamsko jezgro (heširanje, CMS, `HeavyHitters`) je završeno i testirano. Ocjena implementacije (8b) boduje i **efikasnost** i **kvalitet prikaza rezultata (tačnost, vizualizacija, analiza)**, a to još ne postoji. Ovaj dio proizvodi podatke i mjerenja na kojima počivaju grafikoni, poglavlje s rezultatima i zaključak izvještaja.

## Pregled

| Cjelina | Šta | Rezultat | Termin |
|---|---|---|---|
| A | Tehnički dug i testovi koji nedostaju (A1, A3, A4, A5; A2 odgođen) | Ispravljen kod, novi testovi, CTest prolazi | 18–21. 12. |
| B | Evaluacijski program | `stream_hh_eval` + CSV izlaz | 20–23. 12. |
| C | Generator podataka | Zipf generator + tokovi s nepovoljnim redoslijedom | 22–26. 12. |
| D | Eksperimenti E1–E7 | CSV rezultati + bilješka po eksperimentu | 26–30. 12. |

Redoslijed je obavezan: evaluacija ne smije počivati na kodu s poznatom greškom (A prije B), a podaci se lako dodaju tek kad postoji program koji ih čita (B prije C).

---

## A. Tehnički dug i testovi (18–21. 12.)

Izmjene su u modulu kolegice. Ona ih pregleda i prihvata na primopredaji 24. 12.

**A1. `CandidateHeap::replace_min` — sigurnost na izuzetke**
- Problem: trenutni redoslijed je (1) brisanje starog ključa iz mape, (2) kopiranje novog ključa u `heap_[0]` (alokacija), (3) umetanje novog ključa u mapu (alokacija). Ako (2) baci izuzetak, mapa nema stari ključ, a vektor ga ima; ako (3) baci, vektor ima novi ključ, a mapa nema. Invarijanta „mapa i vektor sadrže iste ključeve" je narušena.
- Cilj: *strong exception guarantee*, tj. operacija ili uspije potpuno, ili stanje ostane kao prije.
- Novi redoslijed:
  1. napraviti privremeni `Candidate` s novim ključem (može baciti, ništa nije izmijenjeno);
  2. umetnuti novi ključ u mapu s indeksom 0 (može baciti, a neuspjelo umetanje jednog elementa ne mijenja mapu);
  3. obrisati stari ključ iz mape (ne baca);
  4. premjestiti (`move`) privremeni kandidat u `heap_[0]` (ne baca);
  5. `sift_down(0)` (ne alocira).
- Između koraka 2 i 3 mapa privremeno ima M + 1 ključ; to je bezopasno jer je u tom trenutku niko ne čita.
- Isti princip već koristi `insert` (push + rollback).
- **Odluka: bez izvršnog testa neuspjele alokacije.** Obrazloženje upisati u ODLUKE.md, dosljedno ranijoj odluci za overflow `total_count`: izazivanje `bad_alloc` zahtijevalo bi izmjenu tipova u heapu samo zbog testa. Postojeći nasumični test protiv modela potvrđuje da normalno ponašanje nije pokvareno.

**A2. Jedno traženje u mapi — odgođeno do mjerenja E7**
- Problem: `process` poziva `contains`, pa `increase_priority`, što znači dva traženja i dvije alokacije `std::string` za najčešći slučaj.
- **Odluka: ne raditi u cjelini A.** Ovo je čista optimizacija brzine, pa se radi tek nakon prvog mjerenja propusnosti (E7), da bi izvještaj imao izmjereni rezultat „prije/poslije", a ne samo tvrdnju.
- Mijenja javni interfejs ili tip mape u modulu kolegice, pa se način izmjene dogovara s njom 24. 12.
- Opcije: jedno interno `find` + ažuriranje; heterogeni lookup (C++20, transparentni heš i poređenje) da se traži direktno po `string_view`.
- Ako ne ostane vremena, ide u izvještaj kao moguće poboljšanje.

**A3. Test zastarjelog prioriteta (politika 1)**
- Svrha: pokazati da je tvrdnja iz ODLUKE.md §8 („korijen nije nužno kandidat s najmanjom trenutnom procjenom") stvarno ponašanje koda.
- `HeavyHitters` s `d = 1`: s pet redova par koji se sudara u svim redovima ima vjerovatnoću oko 1/257⁵, a s jednim redom kolizija je zagarantovana među 258 ključeva (golubije rupe).
- Kao u postojećem `test_deliberate_collision`: rekonstruisati heš reda (`mt19937_64{seed}` → prvi izlaz je seed heš funkcije) i naći par x, y koji se sudara.
- Obraditi x jednom, zatim y pet puta. Provjeriti:
  1. sačuvani prioritet od x u heapu je i dalje **1**;
  2. `cms().estimate(x)` je **6** (dijeli brojač s y);
  3. `top_k` za x vraća **6** (svježa procjena);
  4. invarijante heapa vrijede.
- Napomena: test zavisi od načina na koji CMS izvodi seedove redova. Postojeći CMS test ima istu zavisnost; ako se izvođenje promijeni, pad testa je poželjan signal.

**A4. Test popularnog ključa koji kasni**
- Scenarij: `M = 4`; ključevi a, b, c, d obrađeni po 3 puta (svi prioriteti 3); zatim stiže novi ključ x. Bez kolizija za korištene ključeve (provjeriti eksplicitno, kao u `test_equal_estimates`).
- Predviđeno ponašanje:
  - 1. i 2. pojavljivanje x: procjena 1, pa 2, manja od 3, odbijen;
  - 3. pojavljivanje: procjena 3, jednako, postojeći kandidat ostaje;
  - 4. pojavljivanje: procjena 4 > 3, **x ulazi** i izbacuje korijen, a to je `a` (pravilo za jednake prioritete: manji ključ je „manji").
- Provjeriti: x nije kandidat poslije 3. pojavljivanja, jeste poslije 4., izbačen je tačno `a`, invarijante vrijede.
- Ključni uvid za izvještaj: x ulazi iako je tri puta odbijen, jer **CMS broji i odbijena pojavljivanja**. Zato dizajn nije osjetljiv na kasni dolazak popularnog ključa, za razliku od brojanja samo unutar heapa.
- Stvarna slabost (malo w, dug tok, rijetki ključevi s napuhanim procjenama koji izbacuju kandidate s granice) se ne pokazuje jediničnim testom nego eksperimentima E4 i E5. To je i razlog za M > K.

**A5. Sitnica:** komentar u `main.cpp` kaže da je `M = 4K` „preporuka iz CLAUDE.md", ali je tamo nema. Ispraviti komentar; izbor M/K obrazlaže eksperiment E4.

**Gotovo kada:** CTest prolazi (Debug i Release); izmjene i odluke (A1 bez izvršnog testa, A2 odgođen) upisane u ODLUKE.md; kolegica 24. 12. pregleda i prihvati izmjene u svom modulu.

---

## B. Evaluacijski program (20–23. 12.)

Zaseban izvršni program (npr. `stream_hh_eval`), odvojen od interaktivnog demoa.

- Ulaz: datoteka, jedan ključ po liniji.
- Parametri iz komandne linije: `K`, `M`, `w`, `d`, seed, ulazna i izlazna datoteka, režim rada.
- **Režim tačnosti:** tok prolazi kroz `HeavyHitters` i paralelno kroz egzaktno brojanje (`unordered_map`). Na kraju se računaju metrike i izvozi CSV.
- **Režim brzine:** cijeli tok se prvo učita u memoriju (`vector<string>`), mjeri se samo petlja `process` (`steady_clock`), bez egzaktne mape. `top_k` se mjeri odvojeno. Samo Release build, više ponavljanja (npr. 5), prijavljuje se medijana.
- Egzaktna mapa postoji samo u ovom programu, nikad u biblioteci (pravilo iz CLAUDE.md).
- `top_k` se poziva jednom na kraju, ne poslije svakog elementa.

**Metrike (definisati isto u kodu i u izvještaju):**
- apsolutna greška f̂ − f (uvijek ≥ 0 kod CMS-a): prosjek i maksimum;
- udio ključeva s greškom većom od εN, gdje je ε = e/w (porediti s δ = e^(−d));
- relativna greška samo za ključeve s većim f;
- Recall@K = |stvarni Top-K ∩ vraćeni Top-K| / K, uz unaprijed definisano pravilo za jednakosti na K-tom mjestu;
- memorija: CMS analitički (8·d·w + 4·d·L + kandidati), egzaktno kao **donja granica** (zbir dužina različitih ključeva + 8 B po brojaču).

**Prije nego kolegica počne s grafikonima:** dogovoriti fiksan **format CSV-a** (kolone, imena, jedinice). Poslije toga se mijenja samo uz dogovor.

---

## C. Generator podataka (22–26. 12.)

- Zipf tok: parametri N (dužina toka), n (broj različitih ključeva), s (neravnomjernost), seed. Vjerovatnoća ranga r je (1/r^s)/H; u C++ preko `std::discrete_distribution`.
- Tok s nepovoljnim redoslijedom: popularan ključ se pojavljuje tek u drugoj polovini toka.
- Opcionalno, samo ako je jeftino: riječi iz jedne knjige s Project Gutenberga.
- Velike datoteke ne idu u repozitorij; reproduktivnost se postiže generatorom i seedom.
- Za svaki tok zabilježiti statistike: N, broj različitih ključeva, udio prvih K ključeva u toku.

---

## D. Eksperimenti (26–30. 12.)

Rezultate slati kolegici čim koji stigne, ne sve odjednom na kraju. Uz svaki eksperiment ide **kratka bilješka**: hipoteza, parametri, šta se vidi, šta je neočekivano.

| # | Eksperiment | Mijenja se | Mjeri se | Hipoteza | Prioritet |
|---|---|---|---|---|---|
| E1 | Tačnost vs širina | w (d fiksno) | greška, udio > εN | greška opada kao 1/w; udio prekoračenja ≤ δ | visok |
| E2 | Širina vs dubina | d·w ≈ konst. | greška | kompromis pri istoj memoriji | srednji |
| E3 | Neravnomjernost | Zipf s | greška, Recall@K | veće s → bolji Top-K; s blizu 0 → loš Recall (očekivano) | visok |
| E4 | Broj kandidata | M/K | Recall@K, oracle Recall@K | obrazlaže izbor M = 4K | visok |
| E5 | Nepovoljan redoslijed | redoslijed toka: `random`, `heavy_last`, `heavy_first` | Recall@K, promašaji | cijena politike 1 i heurističkog prijema | srednji |
| E6 | Memorija | broj različitih ključeva | bajti | CMS fiksan, egzaktno raste | srednji |
| E7 | Propusnost | N, w, d | elemenata/s | vrijeme raste s d | srednji |

- Za `w` koristiti pomoćnu funkciju „prvi prost broj ≥ n", ne ručno kucane proste brojeve.
- **A2 nakon E7:** prvo izmjeriti propusnost s postojećim kodom, zatim uvesti jedno traženje u mapi (način dogovoren s kolegicom) i izmjeriti ponovo pod istim uslovima. Oba rezultata idu u izvještaj.
- Okruženje (CPU, kompajler, zastavice, OS) upisati u ODLUKE.md.
- Ako se kasni zbog praznika: E1, E3 i E4 imaju prednost; E2 i E6 se pojednostavljuju; proširenja otpadaju.

**Proširenja (samo ako A–D budu gotovi ranije):** politika 1 vs politika 2 za zastarjele prioritete; conservative update; Space-Saving kao bazna linija. Svako mijenja ili dopunjuje algoritam, pa traži zajedničku odluku prije implementacije.

---

## Doprinos izvještaju

Grubi nacrt dva odjeljka, koje kolegica uklapa i ujednačava:
1. **Opis podataka:** generator, parametri, statistike tokova.
2. **Implementacija evaluacije:** program, metrike, način mjerenja brzine i memorije.

## Zajedničke tačke

| Datum | Šta |
|---|---|
| 24. 12. | Primopredaja: objašnjenje izmjene `replace_min` i novih testova (kolegica pregleda i prihvata), dogovor o načinu izmjene za A2, dogovor o formatu CSV-a, kolegica objašnjava svoj modul |
| od 26. 12. | Slanje rezultata i bilješki po eksperimentu |
| prije predaje | Čitanje cijelog izvještaja; kolegica pregleda evaluacijski kod |
| 3–6. 1. | Zajednička priprema prezentacije i odgovora na pitanja |

## Stalne obaveze

- Voditi dnevnik korištenja AI alata (model i svrha) za obaveznu izjavu u izvještaju.
- Provjerene rezultate upisivati u ODLUKE.md zajedno s okruženjem; nikad ne izmišljati rezultate.
- Na odbrani pitanje može dobiti bilo ko od nas dvoje, pa svaki dio mora razumjeti i onaj ko ga nije radio.
