# Stream Heavy Hitters — arhitekturni pregled

## Cilj projekta

Implementirati generički sistem u **C++20** za približno brojanje učestalosti i pronalaženje najčešćih elemenata (*Heavy Hitters*) u tokovima podataka. Osnova su **Count-Min Sketch (CMS)** i **univerzalno heširanje**. Program treba omogućiti upotrebu istog algoritma za različite vrste podataka, bez izmjena njegovog jezgra.

## Glavne komponente

### 1. Univerzalno heširanje

- Ulazni ključ je string (`std::string`), bez obzira predstavlja li IP adresu, hashtag, ID vijesti ili nešto drugo.
- Implementiramo odgovarajuću porodicu univerzalnih heš funkcija za stringove.
- Svaki red CMS matrice koristi nezavisno odabranu heš funkciju.
- Konkretnu matematičku konstrukciju i njen odnos prema garancijama CMS-a potrebno je obrazložiti i provjeriti prije implementacije.

### 2. Count-Min Sketch

- CMS koristi logičku matricu brojača dimenzija **d × w**, gdje je **d** broj redova/heš funkcija, a **w** broj kolona.
- `update(key)` ažurira odgovarajuće brojače i vraća novu procjenu, tj. minimum tih brojača poslije povećanja.
- `estimate(key)` vraća približnu frekvenciju kao minimum odgovarajućih brojača.
- Parametri određuju kompromis između potrošnje memorije, preciznosti i pouzdanosti.
- Fizički raspored matrice u memoriji odabire se tokom implementacije na osnovu jasno obrazloženih prednosti.

### 3. Heavy Hitters / Top-K

- CMS ne čuva identitete svih elemenata, pa je potreban zaseban modul za praćenje kandidata.
- Modul koristi **Min-Heap** i pomoćnu mapu za pronalaženje kandidata i ažuriranje njihovih prioriteta.
- Prati najviše **M** kandidata i može vratiti **K** najbolje rangiranih među njima, uz **K ≤ M**.
- Kada je kapacitet popunjen, novi kandidat može zamijeniti trenutno najmanje rangiranog na osnovu CMS procjene.
- Rezultat je **približna Top-K lista**; potpuna tačnost redoslijeda i članstva nije garantovana.

### 4. Ulaz i prikaz rezultata

- Osnovne algoritamske komponente ne zavise od konkretnog izvora podataka.
- Demonstracija može koristiti sintetičke tokove te podatke poput IP adresa, hashtagova ili ID-ova sadržaja.
- Rezultati se prikazuju u konzoli i po potrebi izvoze za vizualizaciju.

## Provjera i demonstracija

- Automatizovanim testovima provjeravamo heširanje, CMS operacije i održavanje Top-K kandidata.
- Na kontrolisanim primjerima upoređujemo približne frekvencije sa stvarnim vrijednostima radi provjere tačnosti.
- Prikazujemo funkcionalnost, potrošnju memorije i osnovne rezultate; cilj nije dokazati da CMS uvijek nadmašuje egzaktne strukture.
- Za grafikone se po potrebi koristi Python (`pandas`, `matplotlib`).

## Okvir projekta

- **Uključeno:** univerzalno heširanje stringova, CMS, Min-Heap s mapom kandidata, Top-K, testovi i demonstracija.
- **Nije cilj prve verzije:** web aplikacija, baza podataka, distribuirana obrada, vremenski prozori ili paralelizacija.
- Izbor konkretnih C++ klasa, organizacije datoteka, memorijske reprezentacije i pomoćnih biblioteka dio je implementacijskog rada, a ne ovog pregleda.
