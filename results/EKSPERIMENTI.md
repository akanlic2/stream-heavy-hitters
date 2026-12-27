# Eksperimenti

Bilješke uz CSV datoteke iz ovog direktorija. Za svaki eksperiment su
navedeni pitanje, parametri, komanda, hipoteze zapisane prije mjerenja,
rezultati i tumačenje. Kolone CSV-a su opisane u [README.md](README.md).

## Osnovni tok

```powershell
.\build-release\stream_hh_generate.exe --output data/zipf_s1.txt --length 1000000 --keys 100000 --skew 1 --seed 1
```

N = 1.000.000, 100.000 mogućih ključeva, s = 1, seed toka 1. Tok ima
80.828 različitih ključeva. Najčešći ključ čini 8,25 % toka, a prvih 10
ključeva 24,25 %.

## E1a: tačnost u zavisnosti od širine

**Pitanje:** kako greška CMS procjene zavisi od širine `w`?

**Parametri:** osnovni tok, `d = 5`, `K = 10`, `M = 40`. Širine su
257, 521, 1031, 2053 i 4099, tj. prvi prosti brojevi veći od 256, 512,
1024, 2048 i 4096. Seedovi heš funkcija su 1–10. Ukupno je 50 pokretanja,
a rezultati su u `e1a_width.csv`.

**Komanda:**

```powershell
Remove-Item results/e1a_width.csv -ErrorAction SilentlyContinue
foreach ($w in 257, 521, 1031, 2053, 4099) {
    foreach ($seed in 1..10) {
        Write-Host "w=$w seed=$seed"
        .\build-release\stream_hh_eval.exe --mode accuracy --input data/zipf_s1.txt --output results/e1a_width.csv --k 10 --m 40 --width $w --depth 5 --seed $seed | Out-Null
    }
}
(Import-Csv results/e1a_width.csv).Count
```

**Hipoteze** (zapisane prije mjerenja):

1. Prosječna apsolutna greška, usrednjena preko seedova, manja je od
   `N/w` za svaku širinu (3891, 1919, 970, 487 i 244). U jednom redu
   očekivana greška ključa `x` je `(N - f(x)) / w`, a procjena je
   minimum po redovima.
2. Greška opada približno kao `1/w`: pri udvostručenju širine smanji se
   otprilike na pola.
3. `keys_over_error_bound` je 0 za sve širine, jer je granica uz
   `delta = e^(-5)` vrlo oprezna. Udio iznad granice zato posebno
   ispituje E1b.
4. Recall@10 je pri `w = 257` povremeno manji od 1, a od `w = 1031`
   uvijek 1.

**Obrada:** CSV sadrži po jedan red za svako pokretanje, a ova komanda ih
sažima po širini.

```powershell
Import-Csv results/e1a_width.csv | Group-Object width | ForEach-Object {
    $err = $_.Group | Measure-Object mean_absolute_error -Average -Minimum -Maximum
    $max = $_.Group | Measure-Object max_absolute_error -Maximum
    $over = $_.Group | Measure-Object keys_over_error_bound -Sum
    $rel = $_.Group | Measure-Object mean_relative_error_heavy -Average
    $rec = $_.Group | Measure-Object recall_at_k -Average -Minimum
    [pscustomobject]@{
        w = $_.Name
        N_kroz_w = [math]::Round(1000000 / [int]$_.Name)
        greska_prosjek = [math]::Round($err.Average, 1)
        greska_min = [math]::Round($err.Minimum, 1)
        greska_max = [math]::Round($err.Maximum, 1)
        eps_N = [math]::Round(1000000 * [math]::E / [int]$_.Name)
        najveca_greska = $max.Maximum
        iznad_granice = $over.Sum
        rel_teski_pct = [math]::Round(100 * $rel.Average, 2)
        recall_prosjek = $rec.Average
        recall_min = $rec.Minimum
    }
} | Format-Table *
```

**Rezultati** (preko 10 seedova):

| w | N/w | prosječna greška | raspon prosjeka | εN | najveća greška | rel. greška Top-10 | Recall@10 prosjek / min | CMS memorija |
|---|---|---|---|---|---|---|---|---|
| 257 | 3891 | 1764,9 | 1490,0–1935,4 | 10577 | 7177 | 12,08 % | 0,99 / 0,9 | 15.400 B |
| 521 | 1919 | 780,7 | 710,7–841,2 | 5217 | 4666 | 5,44 % | 1 / 1 | 25.960 B |
| 1031 | 970 | 350,5 | 329,0–372,3 | 2637 | 1419 | 2,16 % | 1 / 1 | 46.360 B |
| 2053 | 487 | 143,8 | 133,9–156,8 | 1324 | 697 | 0,89 % | 1 / 1 | 87.240 B |
| 4099 | 244 | 58,0 | 54,0–61,3 | 663 | 514 | 0,40 % | 1 / 1 | 169.080 B |

Prosječna greška se poredi s `N/w`, a najveća greška jednog ključa s `εN`.
Raspon je najmanji i najveći prosjek među pokretanjima.

**Tumačenje:**

1. **Potvrđeno.** Za `w = 257` ključ je u prosjeku precijenjen za 1764,9
   pojavljivanja, a teorija dozvoljava 3891. Višak nastaje jer ključevi
   dijele brojače. Za `w = 4099` iznosi samo 58, jer u svaku kolonu pada
   manje ključeva. I najlošiji prosjek među seedovima je ispod `N/w`.
2. **Djelimično potvrđeno.** Greška opada s širinom, ali brže od
   predviđenog: 2,2–2,5 puta po udvostručenju. Ukupno je pala 30 puta, a
   `1/w` predviđa 16. To nije u suprotnosti s teorijom, koja daje gornju
   granicu. Vjerovatan razlog je što se uz manje ključeva po koloni redovi
   više razlikuju, pa minimum više pomaže. To nije posebno mjereno.
3. **Potvrđeno.** Nijedan ključ nije prešao `εN`. Za `w = 257` najgori
   ključ ima grešku 7177, a prag je 10577. Najbliže pragu je bilo
   `w = 521`: 4666 od 5217.
4. **Potvrđeno.** Za `w = 257` jedno od 10 pokretanja je pronašlo 9 od 10
   ključeva. Od `w = 521` svih 10 je pronađeno u svakom pokretanju, jer su
   greške manje pa rjeđe mijenjaju redoslijed bliskih ključeva.

Relativna greška pokazuje koliko se može vjerovati prijavljenim
frekvencijama. Uz `w = 257` Top-10 ključevi su precijenjeni u prosjeku za
12,08 %, a uz `w = 4099` za 0,40 %.

**Primjer promašaja** (`w = 257`, seed 2): `key-11` je zamijenio `key-10`.
Tačne frekvencije su 7427 i 8155, a procjene 9740 i 9563. `key-11` je
dobio 905 više viška, što je veće od stvarne razlike od 728. Oracle
Recall je također 0,9, pa je uzrok CMS, a ne heap.

**Zaključak:** za prepoznavanje Top-10 na ovom toku bio je dovoljan
`w = 521`, a tačnije frekvencije traže veće `w` i više memorije. Uz sličnu
raspodjelu greška i razmaci između ključeva rastu zajedno s `N`, pa se `w`
bira prema dozvoljenoj grešci kao udjelu toka.

## E1b: tačnost u zavisnosti od dubine

**Pitanje:** kako dubina `d` utiče na to koliko ključeva ima vrlo veliku
grešku?

**Parametri:** osnovni tok, `w = 257`, `K = 10`, `M = 40`, `d` = 1, 2, 3,
4, 5. Seedovi heš funkcija su 1–10. Ukupno je 50 pokretanja, a rezultati
su u `e1b_depth.csv`. Prag velike greške `εN` je 10577 za svaku dubinu.

**Komanda:**

```powershell
Remove-Item results/e1b_depth.csv -ErrorAction SilentlyContinue
foreach ($d in 1..5) {
    foreach ($seed in 1..10) {
        Write-Host "d=$d seed=$seed"
        .\build-release\stream_hh_eval.exe --mode accuracy --input data/zipf_s1.txt --output results/e1b_depth.csv --k 10 --m 40 --width 257 --depth $d --seed $seed | Out-Null
    }
}
(Import-Csv results/e1b_depth.csv).Count
```

**Hipoteze** (zapisane prije mjerenja):

1. Prosječan udio ključeva iznad `εN` manji je od `e^(-d)` za svaku
   dubinu: 36,8 %, 13,5 %, 5,0 %, 1,8 % i 0,67 %.
2. Izmjereni udio je mnogo manji od te granice: oko 4 % za `d = 1` i oko
   0,16 % za `d = 2`. Za `d = 3` očekuje se nekoliko ključeva po
   pokretanju, a za `d = 5` nijedan. Prag uglavnom prelaze ključevi koji
   dijele brojač s nekim od desetak najčešćih, a za više redova to se
   mora desiti u svakom redu.
3. Za `d = 1` prosječna greška je približno `N/w = 3891`, jer nema
   minimuma koji bi je smanjio.
4. Prosječna greška opada s `d`, ali svaki novi red donosi manje
   poboljšanje od prethodnog.

**Kontrola:** za isti seed manji CMS ima iste prve redove kao veći. Zato
za svaki seed greška ne smije porasti s `d`, a redovi za `d = 5` moraju
biti jednaki redovima za `w = 257` u `e1a_width.csv`.

**Obrada:**

```powershell
Import-Csv results/e1b_depth.csv | Group-Object depth | ForEach-Object {
    $err = $_.Group | Measure-Object mean_absolute_error -Average
    $max = $_.Group | Measure-Object max_absolute_error -Maximum
    $over = $_.Group | Measure-Object keys_over_error_bound -Average -Minimum -Maximum
    $rec = $_.Group | Measure-Object recall_at_k -Average -Minimum
    [pscustomobject]@{
        d = $_.Name
        greska_prosjek = [math]::Round($err.Average, 1)
        najveca_greska = $max.Maximum
        iznad_prosjek = $over.Average
        iznad_min = $over.Minimum
        iznad_max = $over.Maximum
        iznad_pct = [math]::Round(100 * $over.Average / 80828, 4)
        delta_pct = [math]::Round(100 * [math]::Exp(-[int]$_.Name), 2)
        recall_prosjek = [math]::Round($rec.Average, 2)
        recall_min = $rec.Minimum
    }
} | Format-Table *
```

**Rezultati** (preko 10 seedova):

| d | prosječna greška | najveća greška | ključeva iznad εN, prosjek (min–max) | udio | granica e^(-d) | Recall@10 prosjek / min |
|---|---|---|---|---|---|---|
| 1 | 3888,5 | 87222 | 3251,1 (2832–4386) | 4,02 % | 36,79 % | 0,10 / 0,1 |
| 2 | 2270,0 | 87013 | 130,8 (83–177) | 0,16 % | 13,53 % | 0,27 / 0,2 |
| 3 | 1991,8 | 44761 | 5,7 (1–12) | 0,0071 % | 4,98 % | 0,76 / 0,5 |
| 4 | 1842,2 | 16147 | 0,2 (0–2) | 0,0002 % | 1,83 % | 0,97 / 0,8 |
| 5 | 1764,9 | 7177 | 0 | 0 % | 0,67 % | 0,99 / 0,9 |

**Kontrola:** uspješna. Svih 10 redova za `d = 5` jednako je redovima za
`w = 257` iz E1a, a greška ni za jedan seed ne raste s `d`.

**Tumačenje:**

1. **Potvrđeno.** Udio ključeva iznad `εN` je za svaku dubinu ispod
   `e^(-d)`. Za `d = 1` teorija dozvoljava 36,79 %, a izmjereno je 4,02 %.
2. **Potvrđeno.** Svaki novi red smanji broj ključeva iznad praga 23–28
   puta: s 3251 na 131, pa na 6. Ključ s lošom kolizijom u jednom redu
   rijetko ima istu nesreću i u sljedećem. Za `d = 5` takvih ključeva nema.
3. **Potvrđeno.** Za `d = 1` prosječna greška je 3888,5, a očekivana 3891.
   Heš funkcije na ovom toku raspoređuju ključeve kako teorija predviđa.
4. **Potvrđeno.** Drugi red smanjuje prosječnu grešku za oko 1619, treći za
   278, četvrti za 150, a peti za 77.

**Dodatno zapažanje:** za Recall nije bila zapisana hipoteza. Za `d = 1`
on je 0,1 u svakom pokretanju. Svi ključevi iz iste kolone tada imaju istu
procjenu, pa rijetki ključevi iz kolone od `key-1` izgledaju jednako česti
kao on i zauzmu ostala mjesta. S dubinom takvi ključevi nestaju, a Recall
raste do 0,99.

**Zaključak:** širina smanjuje uobičajeni višak, a dubina uklanja rijetke
ključeve s ogromnom greškom. Za Top-K je to važno, jer jedan takav ključ
zauzme mjesto pravom. Uz `w = 257` izbor `d = 5` je opravdan. Raspodjelu
iste memorije na `w` i `d` ispituje E2.

## E3: neravnomjernost podataka

**Pitanje:** za kakve tokove Top-K daje dobre rezultate?

**Parametri:** `N`, broj mogućih ključeva i seed toka su kao u osnovnom
toku, a `s` = 0,5; 0,75; 1; 1,25; 1,5. Veće `s` znači da se najčešći
ključevi jače izdvajaju od ostalih. CMS i heap su isti za sve tokove:
`w = 257`, `d = 5`, `K = 10`, `M = 40`. Seedovi heš funkcija su 1–10.
Ukupno je 50 pokretanja, a rezultati su u `e3_skew.csv`.

**Generisanje tokova** (tok za `s = 1` već postoji):

```powershell
foreach ($s in '0.5', '0.75', '1.25', '1.5') {
    .\build-release\stream_hh_generate.exe --output "data/zipf_s$s.txt" --length 1000000 --keys 100000 --skew $s --seed 1
}
```

**Komanda:**

```powershell
Remove-Item results/e3_skew.csv -ErrorAction SilentlyContinue
foreach ($s in '0.5', '0.75', '1', '1.25', '1.5') {
    foreach ($seed in 1..10) {
        Write-Host "s=$s seed=$seed"
        .\build-release\stream_hh_eval.exe --mode accuracy --input "data/zipf_s$s.txt" --output results/e3_skew.csv --k 10 --m 40 --width 257 --depth 5 --seed $seed | Out-Null
    }
}
(Import-Csv results/e3_skew.csv).Count
```

**Hipoteze** (zapisane prije mjerenja):

1. **Što se najčešći ključevi jače izdvajaju, CMS manje griješi.** Veći dio
   toka tada zauzima mali broj kolona, pa većina ključeva dijeli brojače
   samo s rijetkim ključevima. Očekujemo pad prosječne greške s oko 3500
   za `s = 0,5` na nekoliko stotina za `s = 1,5`. Za svaki tok greška
   ostaje ispod `N/w = 3891`.
2. **Algoritam tačnije pronalazi Top-10 kada se najčešći ključevi jasno
   izdvajaju.** Kada su frekvencije bliske, i mala razlika u greškama
   mijenja redoslijed. Očekujemo Recall@10 od 0,3–0,6 za `s = 0,5`,
   0,7–0,9 za `s = 0,75`, oko 0,99 za `s = 1` i 1 za veće `s`.
3. **Prijavljene frekvencije Top-10 ključeva upotrebljive su samo kada su
   ti ključevi zaista česti.** Ista greška malo znači velikom ključu, a
   mnogo malom. Očekujemo prosječnu relativnu grešku od oko 500 % za
   `s = 0,5` i oko 1–2 % za `s = 1,5`.
4. **Kada nema izrazito čestih ključeva, heap ne pogoršava rezultat.**
   Rijedak ključ s velikim viškom rijetko stiže, pa mu je prioritet u
   heapu zastario i teže istisne čest ključ. Zato za `s = 0,5` očekujemo
   da je Recall u prosjeku bar jednak oracle Recallu.

**Kontrola:** redovi za `s = 1` moraju biti jednaki redovima za `w = 257`
u `e1a_width.csv`.

**Obrada:**

```powershell
Import-Csv results/e3_skew.csv | Group-Object dataset | ForEach-Object {
    $err = $_.Group | Measure-Object mean_absolute_error -Average -Minimum -Maximum
    $max = $_.Group | Measure-Object max_absolute_error -Maximum
    $rel = $_.Group | Measure-Object mean_relative_error_heavy -Average
    $rec = $_.Group | Measure-Object recall_at_k -Average -Minimum -Maximum
    $ora = $_.Group | Measure-Object oracle_recall_at_k -Average
    [pscustomobject]@{
        tok = $_.Name
        greska_prosjek = [math]::Round($err.Average, 1)
        greska_min = [math]::Round($err.Minimum, 1)
        greska_max = [math]::Round($err.Maximum, 1)
        najveca_greska = $max.Maximum
        rel_teski_pct = [math]::Round(100 * $rel.Average, 2)
        recall_prosjek = [math]::Round($rec.Average, 2)
        recall_min = $rec.Minimum
        recall_max = $rec.Maximum
        oracle_prosjek = [math]::Round($ora.Average, 2)
    }
} | Format-Table *
```

**Rezultati** (preko 10 seedova):

| s | različitih ključeva | prosječna greška (raspon) | najveća greška | rel. greška Top-10 | Recall@10 prosjek (min–max) | oracle prosjek |
|---|---|---|---|---|---|---|
| 0,5 | 99.821 | 3550,4 (3355,8–3640,3) | 4450 | 496,45 % | 0,74 (0,4–0,9) | 0,70 |
| 0,75 | 97.856 | 2990,5 (2723,8–3136,4) | 5191 | 71,33 % | 0,99 (0,9–1) | 0,99 |
| 1 | 80.828 | 1764,9 (1490,0–1935,4) | 7177 | 12,08 % | 0,99 (0,9–1) | 0,99 |
| 1,25 | 38.199 | 616,3 (468,1–721,5) | 5179 | 2,45 % | 1 (1–1) | 1 |
| 1,5 | 11.713 | 156,7 (112,3–193,9) | 2886 | 0,59 % | 1 (1–1) | 1 |

**Kontrola:** uspješna. Svih 10 redova za `s = 1` jednako je redovima iz E1a.

**Tumačenje:**

1. **Potvrđeno: CMS manje griješi kada se najčešći ključevi izdvajaju.**
   Uz isti CMS tipičan ključ dobije 3550 pojavljivanja viška za `s = 0,5`,
   a samo 157 za `s = 1,5`. Tada je veći dio toka u malo kolona, pa ih
   većina ključeva izbjegne u bar jednom redu.
2. **Djelimično potvrđeno: Top-10 je tačniji kada se ključevi izdvajaju.**
   Smjer je tačan, ali je algoritam bio bolji od očekivanog: 0,74 umjesto
   0,3–0,6 za `s = 0,5` i 0,99 umjesto 0,7–0,9 za `s = 0,75`. Višak je
   sličniji među ključevima nego što smo pretpostavili, pa manje kvari
   redoslijed.
3. **Potvrđeno: prijavljene frekvencije su upotrebljive samo za zaista
   česte ključeve.** Top-10 ključevi su precijenjeni u prosjeku za 496 %
   za `s = 0,5`, a za 0,59 % za `s = 1,5`.
4. **Potvrđeno: heap ne pogoršava rezultat kada nema izrazito čestih
   ključeva.** Za `s = 0,5` Recall je 0,74, a oracle 0,70. Heap je bio
   bolji u 4 pokretanja, a lošiji ni u jednom. Razlika je mala.

**Primjer promašaja** (`s = 0,5`, seed 2, Recall 0,4): od šest pogrešnih
ključeva četiri su tačnog ranga 11–18, a dva su rijetka. `key-52400` se
pojavio 7 puta i ima istu procjenu (4162) kao `key-7`, koji se pojavio 619
puta. `key-1` je ostao prvi, s procjenom 4953.

**Zaključak:** algoritam je pouzdan kada se najčešći ključevi izdvajaju od
ostalih. Uz `w = 257` to vrijedi od `s = 0,75`, dok za `s = 0,5` rezultat
zavisi od izbora heš funkcija. Pronaći najčešće ključeve lakše je nego
tačno izmjeriti njihovu frekvenciju: za `s = 0,75` Recall je 0,99, a
frekvencije su precijenjene u prosjeku za 71 %.

## E4: broj kandidata

**Pitanje:** koliko kandidata `M` heap treba pamtiti da bi dobro pronašao
Top-10?

**Parametri:** tokovi za `s = 1` i `s = 0,5`, `w = 257`, `d = 5`,
`K = 10`. Broj kandidata `M` je 10, 20, 40, 80 i 160, tj. 1, 2, 4, 8 i 16
puta `K`. Seedovi heš funkcija su 1–10. Ukupno je 100 pokretanja, a
rezultati su u `e4_candidates.csv`.

**Komanda:**

```powershell
Remove-Item results/e4_candidates.csv -ErrorAction SilentlyContinue
foreach ($s in '1', '0.5') {
    foreach ($m in 10, 20, 40, 80, 160) {
        foreach ($seed in 1..10) {
            Write-Host "s=$s M=$m seed=$seed"
            .\build-release\stream_hh_eval.exe --mode accuracy --input "data/zipf_s$s.txt" --output results/e4_candidates.csv --k 10 --m $m --width 257 --depth 5 --seed $seed | Out-Null
        }
    }
}
(Import-Csv results/e4_candidates.csv).Count
```

**Hipoteze** (zapisane prije mjerenja):

1. **Kada se najčešći ključevi izdvajaju, dovoljno je malo kandidata.**
   Oni stalno pristižu i imaju velike procjene, pa ih heap teško izbaci.
   Za `s = 1` očekujemo Recall od bar 0,9 već za `M = 10`, a od `M = 20`
   oko 0,99, jednako kao oracle.
2. **Kada su ključevi bliski, premalo kandidata kvari rezultat.** Pravi
   ključ s dna liste tada lako ispadne iz heapa. Za `s = 0,5` očekujemo da
   `M = 10` ima niži Recall od `M = 40`, za koji je u E3 izmjereno 0,74.
3. **Poslije neke veličine dodatni kandidati ne pomažu.** Veći heap se
   ponaša sve sličnije oracle-u, koji pamti sve ključeve. Za `s = 0,5`
   očekujemo da Recall za `M = 160` ne bude bolji nego za `M = 40`, nego
   između 0,70 (oracle) i 0,74.
4. **`M = 4K` je razuman izbor.** Očekujemo da `M = 40` na oba toka bude
   najviše 0,02 ispod najboljeg izmjerenog prosječnog Recalla.

**Kontrola:** za isti tok i seed oracle Recall i greške CMS-a moraju biti
isti za svako `M`, jer CMS ne zavisi od heapa. Redovi za `M = 40` moraju
biti jednaki redovima iz E3.

**Obrada:**

```powershell
Import-Csv results/e4_candidates.csv | Group-Object dataset, m | ForEach-Object {
    $rec = $_.Group | Measure-Object recall_at_k -Average -Minimum -Maximum
    $ora = $_.Group | Measure-Object oracle_recall_at_k -Average
    $mem = $_.Group | Measure-Object candidates_bytes_lb -Average
    [pscustomobject]@{
        tok = $_.Group[0].dataset
        M = $_.Group[0].m
        recall_prosjek = [math]::Round($rec.Average, 2)
        recall_min = $rec.Minimum
        recall_max = $rec.Maximum
        oracle_prosjek = [math]::Round($ora.Average, 2)
        kandidati_B = [math]::Round($mem.Average)
    }
} | Format-Table *
```

**Rezultati** (preko 10 seedova):

| s | M | Recall@10 prosjek (min–max) | oracle prosjek | kandidati, donja granica |
|---|---|---|---|---|
| 1 | 10 | 0,99 (0,9–1) | 0,99 | 262 B |
| 1 | 20 | 0,99 (0,9–1) | 0,99 | 543 B |
| 1 | 40 | 0,99 (0,9–1) | 0,99 | 1117 B |
| 1 | 80 | 0,99 (0,9–1) | 0,99 | 2342 B |
| 1 | 160 | 0,99 (0,9–1) | 0,99 | 4911 B |
| 0,5 | 10 | 0,77 (0,4–1) | 0,70 | 268 B |
| 0,5 | 20 | 0,75 (0,4–0,9) | 0,70 | 570 B |
| 0,5 | 40 | 0,74 (0,4–0,9) | 0,70 | 1205 B |
| 0,5 | 80 | 0,73 (0,4–0,9) | 0,70 | 2491 B |
| 0,5 | 160 | 0,73 (0,4–0,9) | 0,70 | 5079 B |

**Kontrola:** uspješna. Greške CMS-a i oracle ne zavise od `M`, a redovi za
`M = 40` jednaki su redovima iz E3.

**Tumačenje:**

1. **Potvrđeno: kada se najčešći ključevi izdvajaju, dovoljno je malo
   kandidata.** Za `s = 1` Recall je 0,99 već za `M = 10`, a veći heap ga
   ne mijenja. Jedini promašaj pravi CMS.
2. **Nije potvrđeno: premalo kandidata nije pokvarilo rezultat.** Za
   `s = 0,5` najbolji je bio `M = 10`, s Recallom 0,77. Vjerovatan razlog
   je što se izbačen čest ključ brzo vrati: CMS ga broji i kada nije u
   heapu.
3. **Potvrđeno: dodatni kandidati ne pomažu.** Za `M = 160` Recall je 0,73,
   između oracle-a (0,70) i vrijednosti za `M = 40` (0,74). Veći heap
   vjerovatno duže čuva i rijetke ključeve s velikim viškom.
4. **Djelimično potvrđeno: `M = 4K` je razuman izbor.** Za `s = 1` jednak
   je najboljem. Za `s = 0,5` zaostaje za 0,03, više od dozvoljenih 0,02.
   To su 3 ključa od 100.

**Zaključak:** kada su ključevi izmiješani kroz tok, veći heap od `K` nije
poboljšao rezultat. To još ne znači da je `M = K` dovoljno: čest ključ koji
prestane stizati ne može se vratiti u heap. Taj slučaj ispituje E5, pa se
izbor `M` donosi poslije njega.

## E5: nepovoljan redoslijed

**Pitanje:** koliko redoslijed ključeva utiče na Top-10 i pomaže li tada
veći heap?

**Parametri:** tokovi za `s = 1` i `s = 0,5` u tri redoslijeda. U `random`
su ključevi izmiješani. U `heavy_first` ključevi ranga 1–10 stižu svi na
početku, a u `heavy_last` svi na kraju. Frekvencije su iste u sva tri
redoslijeda. `M` je 10 i 40, uz `w = 257`, `d = 5` i `K = 10`. Seedovi heš
funkcija su 1–10. Ukupno je 120 pokretanja, a rezultati su u
`e5_order.csv`.

**Generisanje tokova** (tokovi za `random` već postoje):

```powershell
foreach ($s in '1', '0.5') {
    foreach ($order in 'heavy_first', 'heavy_last') {
        .\build-release\stream_hh_generate.exe --output "data/zipf_s${s}_$order.txt" --length 1000000 --keys 100000 --skew $s --seed 1 --order $order
    }
}
```

**Komanda:**

```powershell
Remove-Item results/e5_order.csv -ErrorAction SilentlyContinue
foreach ($s in '1', '0.5') {
    foreach ($suffix in '', '_heavy_first', '_heavy_last') {
        foreach ($m in 10, 40) {
            foreach ($seed in 1..10) {
                Write-Host "s=$s$suffix M=$m seed=$seed"
                .\build-release\stream_hh_eval.exe --mode accuracy --input "data/zipf_s$s$suffix.txt" --output results/e5_order.csv --k 10 --m $m --width 257 --depth 5 --seed $seed | Out-Null
            }
        }
    }
}
(Import-Csv results/e5_order.csv).Count
```

**Hipoteze** (zapisane prije mjerenja):

1. **Čest ključ koji rano prestane stizati može ispasti iz malog heapa.**
   Njegov zapisani broj zastari, pa ga pretekne rjeđi ključ koji i dalje
   stiže. Za `s = 1`, `heavy_first` i `M = 10` očekujemo Recall od oko 0,9
   ili malo manje, jer najčešće ispada ključ s dna liste.
2. **Veći heap štiti takav ključ kada se česti ključevi izdvajaju.** Tada
   umjesto njega ispadaju mnogo rjeđi kandidati. Za `s = 1`, `heavy_first`
   i `M = 40` očekujemo oko 0,99, jednako kao oracle.
3. **Kada se ključevi ne izdvajaju, ni veći heap ne pomaže.** Zapisani broj
   najčešćeg ključa tada je manji od viška koji do kraja dobiju obični
   ključevi. Za `s = 0,5` i `heavy_first` očekujemo Recall blizu 0 i za
   `M = 10` i za `M = 40`.
4. **Kasni dolazak čestih ključeva nije problem.** Oni stalno stižu na kraju
   toka, pa im je zapisani broj svjež. Za `heavy_last` očekujemo Recall koji
   nije niži nego za `random`, na oba toka i za oba `M`.

**Kontrola:** za isti `s` i seed greške CMS-a i oracle moraju biti isti za
sva tri redoslijeda i oba `M`. Redovi za `random` moraju biti jednaki
redovima iz E4.

**Obrada:**

```powershell
Import-Csv results/e5_order.csv | Group-Object dataset, m | ForEach-Object {
    $rec = $_.Group | Measure-Object recall_at_k -Average -Minimum -Maximum
    $ora = $_.Group | Measure-Object oracle_recall_at_k -Average
    [pscustomobject]@{
        tok = $_.Group[0].dataset
        M = $_.Group[0].m
        recall_prosjek = [math]::Round($rec.Average, 2)
        recall_min = $rec.Minimum
        recall_max = $rec.Maximum
        oracle_prosjek = [math]::Round($ora.Average, 2)
    }
} | Format-Table *
```

**Rezultati** (preko 10 seedova):

| s | redoslijed | Recall@10, M = 10 (min–max) | Recall@10, M = 40 (min–max) | oracle prosjek |
|---|---|---|---|---|
| 1 | `random` | 0,99 (0,9–1) | 0,99 (0,9–1) | 0,99 |
| 1 | `heavy_first` | 0,87 (0,8–0,9) | 0,99 (0,9–1) | 0,99 |
| 1 | `heavy_last` | 0,99 (0,9–1) | 0,99 (0,9–1) | 0,99 |
| 0,5 | `random` | 0,77 (0,4–1) | 0,74 (0,4–0,9) | 0,70 |
| 0,5 | `heavy_first` | 0 (0–0) | 0 (0–0) | 0,70 |
| 0,5 | `heavy_last` | 0,80 (0,4–1) | 0,78 (0,4–1) | 0,70 |

**Kontrola:** uspješna. Greške CMS-a i oracle ne zavise od redoslijeda, a
redovi za `random` jednaki su redovima iz E4.

**Tumačenje:**

1. **Potvrđeno: čest ključ koji rano prestane stizati može ispasti iz
   malog heapa.** Za `s = 1` i `M = 10` Recall pada s 0,99 na 0,87. Oracle
   je ostao 0,99, pa je ključeve izgubio heap, a ne CMS.
2. **Potvrđeno: veći heap štiti takav ključ kada se česti ključevi
   izdvajaju.** Uz `M = 40` Recall je ponovo 0,99, jednak oracle-u. Svako
   od 10 pokretanja bilo je bolje nego uz `M = 10`.
3. **Potvrđeno: kada se ključevi ne izdvajaju, ni veći heap ne pomaže.**
   Za `s = 0,5` Recall je 0 u svih 20 pokretanja. Zapisani broj čestog
   ključa ostaje mali, a obični ključevi ga do kraja preteknu zbog viška.
4. **Potvrđeno: kasni dolazak čestih ključeva nije problem.** Recall za
   `heavy_last` nigdje nije niži nego za `random`.

**Zaključak:** zadržava se `M = 4K`. Prema E4 to na izmiješanom toku može
koštati nekoliko ključeva od 100, ali čuva rezultat kada česti ključevi
stignu samo na početku i izdvajaju se. Mjereni su samo `M = 10` i `M = 40`,
pa nije pokazano da je 40 najmanja dovoljna vrijednost.

**Ograničenje algoritma:** heap osvježava broj ključa samo kada taj ključ
stigne. Zato može izgubiti sve prave Top-10 ključeve ako su stigli rano i
nisu se dovoljno izdvajali.

## E2: širina naspram dubine uz istu memoriju

**Pitanje:** kako najbolje podijeliti istu memoriju CMS-a na redove i
kolone?

**Parametri:** osnovni tok, `K = 10`, `M = 40`. Memorija CMS-a je oko
46 KB, kao za `w = 1031` i `d = 5` u E1a. Za svaku dubinu `w` je najveći
prost broj uz koji memorija, s koeficijentima heš funkcija, ne prelazi
46.360 B:

| d | 1 | 2 | 3 | 5 | 8 | 10 |
|---|---|---|---|---|---|---|
| w | 5659 | 2767 | 1801 | 1031 | 593 | 449 |

Seedovi heš funkcija su 1–10. Ukupno je 60 pokretanja, a rezultati su u
`e2_shape.csv`. Broj ključeva iznad `εN` se ne poredi, jer prag zavisi od
širine.

**Komanda:**

```powershell
Remove-Item results/e2_shape.csv -ErrorAction SilentlyContinue
$width = @{ 1 = 5659; 2 = 2767; 3 = 1801; 5 = 1031; 8 = 593; 10 = 449 }
foreach ($d in 1, 2, 3, 5, 8, 10) {
    $w = $width[$d]
    foreach ($seed in 1..10) {
        Write-Host "d=$d w=$w seed=$seed"
        .\build-release\stream_hh_eval.exe --mode accuracy --input data/zipf_s1.txt --output results/e2_shape.csv --k 10 --m 40 --width $w --depth $d --seed $seed | Out-Null
    }
}
(Import-Csv results/e2_shape.csv).Count
```

**Hipoteze** (zapisane prije mjerenja):

1. **Tipičan ključ najmanje griješi uz jedan širok red.** Tada svaki ključ
   dijeli brojač s najmanje drugih ključeva. Očekujemo prosječnu grešku od
   oko 180 za `d = 1`, a zatim rast s dubinom do nekoliko stotina za
   `d = 10`.
2. **Jedan red ipak daje loš Top-10.** Ključevi iz kolone od `key-1` imaju
   istu procjenu kao on i zauzmu ostala mjesta, a drugi red koji bi ih
   ispravio ne postoji. Za `d = 1` očekujemo Recall od oko 0,1–0,2.
3. **Za Top-10 je bolja srednja dubina.** Već dva široka reda uklanjaju
   većinu lažno popularnih ključeva, a previše uskih redova povećava višak
   svima. Očekujemo Recall od oko 0,99 za `d = 2` do `d = 5`, a za
   `d = 10` ne bolji nego za `d = 5`.
4. **Najveća greška naglo pada s dubinom.** Za `d = 1` neki ključ dijeli
   kolonu s `key-1`, pa očekujemo najveću grešku iznad 80.000. Već za
   `d = 2` ona bi trebala biti višestruko manja.

**Kontrola:** redovi za `d = 5` moraju biti jednaki redovima za
`w = 1031` u `e1a_width.csv`.

**Obrada:**

```powershell
Import-Csv results/e2_shape.csv | Group-Object depth | ForEach-Object {
    $err = $_.Group | Measure-Object mean_absolute_error -Average -Minimum -Maximum
    $max = $_.Group | Measure-Object max_absolute_error -Average -Maximum
    $rel = $_.Group | Measure-Object mean_relative_error_heavy -Average
    $rec = $_.Group | Measure-Object recall_at_k -Average -Minimum
    [pscustomobject]@{
        d = $_.Name
        w = $_.Group[0].width
        cms_B = $_.Group[0].cms_bytes
        greska_prosjek = [math]::Round($err.Average, 1)
        greska_min = [math]::Round($err.Minimum, 1)
        greska_max = [math]::Round($err.Maximum, 1)
        najveca_prosjek = [math]::Round($max.Average)
        najveca_greska = $max.Maximum
        rel_teski_pct = [math]::Round(100 * $rel.Average, 2)
        recall_prosjek = [math]::Round($rec.Average, 2)
        recall_min = $rec.Minimum
    }
} | Format-Table *
```

**Rezultati** (preko 10 seedova):

| d | w | memorija | prosječna greška (raspon) | najveća greška, prosjek / najviše | rel. greška Top-10 | Recall@10 prosjek / min |
|---|---|---|---|---|---|---|
| 1 | 5659 | 46.296 B | 172,2 (165,8–178,6) | 82634 / 82824 | 0,58 % | 0,1 / 0,1 |
| 2 | 2767 | 46.320 B | 139,6 (131,6–146,0) | 17536 / 82622 | 0,89 % | 0,87 / 0,6 |
| 3 | 1801 | 46.296 B | 202,9 (192,5–212,2) | 2671 / 4218 | 1,25 % | 1 / 1 |
| 5 | 1031 | 46.360 B | 350,5 (329,0–372,3) | 1191 / 1419 | 2,16 % | 1 / 1 |
| 8 | 593 | 46.144 B | 616,7 (535,4–680,4) | 1440 / 1737 | 4,30 % | 1 / 1 |
| 10 | 449 | 46.160 B | 835,1 (629,3–925,5) | 1636 / 1752 | 5,56 % | 1 / 1 |

Najveća greška je za svako pokretanje greška najgoreg ključa. Prikazani su
prosjek tih vrijednosti i najveća od njih.

**Kontrola:** uspješna. Redovi za `d = 5` jednaki su redovima za
`w = 1031` iz E1a.

**Tumačenje:**

1. **Djelimično potvrđeno: tipičan ključ najmanje griješi uz plitak CMS,
   ali ne uz jedan red.** Najmanja prosječna greška je za `d = 2` (139,6),
   a ne za `d = 1` (172,2). Uz jedan red prosjek povećavaju ključevi koji
   dijele kolonu s čestim ključem. Uz dva reda takav ključ obično izbjegne
   čest ključ u drugom redu. Od `d = 3` greška raste do 835,1, jer su redovi
   sve uži. Za `d = 1` greška je blizu `N/w = 177`, kao u E1b.
2. **Potvrđeno: jedan red daje loš Top-10.** Recall je 0,1 u svakom
   pokretanju, a najgori ključ dobije oko 82.600 viška, tj. sva pojavljivanja
   `key-1`. Frekvencije pravih Top-10 ključeva su ipak najtačnije (0,58 %):
   CMS dobro procjenjuje njihove brojeve, ali na listu stavlja pogrešne
   ključeve.
3. **Djelimično potvrđeno: za Top-10 je bolja srednja dubina.** Od `d = 3`
   do `d = 10` Recall je 1 u svakom pokretanju, pa `d = 10` nije bolji od
   `d = 5`. Za `d = 2` Recall je 0,87, a ne oko 0,99: u 3 od 10 pokretanja
   pao je na 0,6. Najveće greške od 20.866 do 82.622 u tim pokretanjima
   upućuju na ključeve koji su s čestim ključem dijelili kolonu u oba reda.
4. **Potvrđeno: najveća greška naglo pada s dubinom.** U tipičnom
   pokretanju iznosi 82.634 za `d = 1`, 17.536 za `d = 2` i 2671 za `d = 3`.

**Dodatno zapažanje:** najveća greška je najmanja za `d = 5` (1191), a za
`d = 8` i `d = 10` ponovo raste. Uski redovi povećavaju višak svim
ključevima, pa i najgorem.

**Zaključak:** uz istu memoriju za ovaj tok su najbolje tri do pet
redova. `d = 3` ima najmanju prosječnu grešku među podjelama sa savršenim
Top-10, a `d = 5` najmanju najveću grešku. Jedan red nije upotrebljiv za
Top-K, a dva reda ponekad nisu dovoljna. Podrazumijevano `d = 5` je dobar
izbor.

## E6: memorija

**Pitanje:** koliko memorije CMS štedi u odnosu na egzaktno brojanje i
kada se ušteda isplati?

**Parametri:** tokovi s `N = 1.000.000`, `s = 1`, seed toka 1 i 1000,
10.000, 100.000 i 1.000.000 mogućih ključeva. Tok sa 100.000 ključeva je
osnovni tok. `w = 257`, `d = 5`, `K = 10`, `M = 40`. Memorija ne zavisi od
seeda heš funkcija, pa je svaki tok obrađen jednom, sa seedom 1. Rezultati
su u `e6_memory.csv`.

Memorija je izračunata, a ne izmjerena (ODLUKE.md, odjeljak 11). Za
egzaktno brojanje to je donja granica: dužina ključa i 8 B za brojač, bez
troška `std::string` objekta i čvorova mape.

**Generisanje tokova:**

```powershell
foreach ($keys in '1000', '10000', '1000000') {
    .\build-release\stream_hh_generate.exe --output "data/zipf_s1_keys$keys.txt" --length 1000000 --keys $keys --skew 1 --seed 1
}
```

**Komanda:**

```powershell
Remove-Item results/e6_memory.csv -ErrorAction SilentlyContinue
foreach ($file in 'zipf_s1_keys1000', 'zipf_s1_keys10000', 'zipf_s1', 'zipf_s1_keys1000000') {
    Write-Host $file
    .\build-release\stream_hh_eval.exe --mode accuracy --input "data/$file.txt" --output results/e6_memory.csv --k 10 --m 40 --width 257 --depth 5 --seed 1 | Out-Null
}
(Import-Csv results/e6_memory.csv).Count
```

**Hipoteze** (zapisane prije mjerenja):

1. **CMS zauzima istu memoriju bez obzira na broj ključeva.** Njegova
   veličina zavisi samo od `w`, `d` i najveće dužine ključa. Očekujemo
   15.400 B za sva četiri toka, uz oko 1,1 KB za kandidate.
2. **Memorija egzaktnog brojanja raste s brojem različitih ključeva.**
   Svaki novi ključ mora biti zapamćen. Iz Zipfove raspodjele očekujemo
   oko 1000, 10.000, 80.800 i 217.000 različitih ključeva, a donju
   granicu od oko 14,9 KB, 159 KB, 1,36 MB i 3,8 MB.
3. **CMS se isplati tek kada različitih ključeva ima mnogo.** Uz 1000
   ključeva donja granica za egzaktno brojanje je otprilike jednaka
   memoriji CMS-a, a s kandidatima CMS je i veći. Uz 1.000.000 mogućih
   ključeva egzaktno brojanje treba bar oko 250 puta više memorije.

**Obrada:**

```powershell
Import-Csv results/e6_memory.csv | ForEach-Object {
    $sketch = [int]$_.cms_bytes + [int]$_.candidates_bytes_lb
    [pscustomobject]@{
        tok = $_.dataset
        razlicitih = $_.n_distinct
        cms_B = $_.cms_bytes
        kandidati_B = $_.candidates_bytes_lb
        sketch_ukupno_B = $sketch
        egzaktno_lb_B = $_.exact_bytes_lb
        odnos = [math]::Round([double]$_.exact_bytes_lb / $sketch, 2)
        greska_prosjek = [math]::Round([double]$_.mean_absolute_error, 1)
        recall = $_.recall_at_k
    }
} | Format-Table *
```

**Rezultati** (seed 1):

| mogućih ključeva | različitih | CMS | kandidati | ukupno | egzaktno, donja granica | odnos | prosječna greška | Recall@10 |
|---|---|---|---|---|---|---|---|---|
| 1000 | 1000 | 15.400 B | 1102 B | 16.502 B | 14.893 B | 0,90 | 555,5 | 1 |
| 10.000 | 10.000 | 15.400 B | 1110 B | 16.510 B | 158.894 B | 9,62 | 1396,4 | 1 |
| 100.000 | 80.828 | 15.400 B | 1118 B | 16.518 B | 1.362.971 B | 82,51 | 1897,1 | 1 |
| 1.000.000 | 216.837 | 15.400 B | 1122 B | 16.522 B | 3.815.830 B | 230,95 | 2216,8 | 1 |

Odnos je donja granica za egzaktno brojanje podijeljena s memorijom CMS-a i
kandidata.

**Tumačenje:**

1. **Potvrđeno: CMS zauzima istu memoriju bez obzira na broj ključeva.**
   CMS ima 15.400 B u sva četiri toka, a kandidati 1102–1122 B. Razlika
   kod kandidata dolazi samo od dužine imena ključeva.
2. **Potvrđeno: memorija egzaktnog brojanja raste s brojem različitih
   ključeva.** Broj različitih ključeva je 1000, 10.000, 80.828 i 216.837,
   a donja granica 14.893 B, 158.894 B, 1,36 MB i 3,82 MB, kako je
   predviđeno.
3. **Potvrđeno: CMS se isplati tek kada različitih ključeva ima mnogo.**
   Uz 1000 ključeva donja granica za egzaktno brojanje je manja od memorije
   CMS-a i kandidata (odnos 0,90). Uz 216.837 ključeva egzaktno brojanje
   treba bar 231 put više memorije.

**Dodatno zapažanje:** prosječna greška raste s brojem ključeva, s 555,5
na 2216,8, iako su `N` i CMS isti. Uz 1000 ključeva u koloni su u prosjeku
oko 4 ključa, pa minimum po redovima lako nađe red bez čestih ključeva. Uz
216.837 ključeva u koloni ih je oko 840 i svi redovi nose sličan višak.
Ovo je isti razlog kao u E1a, gdje se broj ključeva po koloni smanjivao s
rastom `w`.

**Zaključak:** memorija CMS-a ne zavisi od toka, a memorija egzaktnog
brojanja raste s brojem različitih ključeva. Stvarna mapa troši više od
donje granice, procjena je 60–80 B po ključu za `unordered_map` u GCC-u,
ali to nije izmjereno. CMS ima smisla kada je različitih ključeva mnogo, a
uz malo ključeva egzaktno brojanje je malo i nema grešku.

## E7: brzina

**Pitanje:** koliko elemenata u sekundi sistem obradi i od čega to zavisi?

**Parametri:** režim `speed`, Release build, `K = 10`, `M = 40`, seed 1,
5 ponavljanja i medijana. Mjeri se samo petlja `process`; tok je prethodno
učitan u memoriju. Mijenja se jedan parametar, a ostali su osnovni
(`N = 1.000.000`, `w = 257`, `d = 5`):

- dubina `d` = 1, 2, 3, 5, 8, 10;
- širina `w` = 257, 4099, 65537, 1048583 (prvi prosti brojevi veći od
  2^8, 2^12, 2^16 i 2^20);
- dužina toka `N` = 100.000, 1.000.000, 10.000.000.

Osnovna postavka se zato mjeri tri puta, po jednom u svakoj grupi.
Rezultati su u `e7_speed.csv`.

**Okruženje:** AMD Ryzen 5 5625U (6 jezgara, L2 512 KB po jezgru, L3
16 MB), 16 GB RAM, Windows 11, GCC 13.2.0, Release build. Za vrijeme
mjerenja ostali programi su zatvoreni, a računar je na struji.

**Generisanje tokova** (tok s `N = 1.000.000` je osnovni tok):

```powershell
foreach ($n in '100000', '10000000') {
    .\build-release\stream_hh_generate.exe --output "data/zipf_s1_n$n.txt" --length $n --keys 100000 --skew 1 --seed 1
}
```

**Komanda:**

```powershell
Remove-Item results/e7_speed.csv -ErrorAction SilentlyContinue
foreach ($d in 1, 2, 3, 5, 8, 10) {
    Write-Host "d=$d"
    .\build-release\stream_hh_eval.exe --mode speed --input data/zipf_s1.txt --output results/e7_speed.csv --k 10 --m 40 --width 257 --depth $d --seed 1 --repeats 5 | Out-Null
}
foreach ($w in 257, 4099, 65537, 1048583) {
    Write-Host "w=$w"
    .\build-release\stream_hh_eval.exe --mode speed --input data/zipf_s1.txt --output results/e7_speed.csv --k 10 --m 40 --width $w --depth 5 --seed 1 --repeats 5 | Out-Null
}
foreach ($file in 'zipf_s1_n100000', 'zipf_s1', 'zipf_s1_n10000000') {
    Write-Host $file
    .\build-release\stream_hh_eval.exe --mode speed --input "data/$file.txt" --output results/e7_speed.csv --k 10 --m 40 --width 257 --depth 5 --seed 1 --repeats 5 | Out-Null
}
(Import-Csv results/e7_speed.csv).Count
```

**Hipoteze** (zapisane prije mjerenja):

1. **Vrijeme obrade raste približno linearno s dubinom.** Svaki element
   heširamo `2d` puta, jednom u `update` i jednom u `estimate`. Rad s
   heapom i mapom ne zavisi od `d`, pa očekujemo da je `d = 10` sporiji od
   `d = 5` za faktor između 1,5 i 2.
2. **Širina ne utiče na brzinu dok brojači staju u keš procesora.**
   Posao po elementu ne zavisi od `w`. Za `w` do 65537 očekujemo propusnost
   unutar ±10 % od `w = 257`. Za `w = 1048583` brojači zauzimaju 40 MB i
   ne staju u L3 keš, pa očekujemo primjetno usporenje.
3. **Propusnost ne zavisi od dužine toka.** Svaki element košta isto. Za
   `N = 1.000.000` i `N = 10.000.000` očekujemo propusnost unutar ±10 %.
   Za `N = 100.000` jedno ponavljanje je kratko, pa je mjerenje manje
   pouzdano.
4. **`top_k` je zanemarivo brz u odnosu na obradu toka.** On obrađuje samo
   40 kandidata, a ne milion elemenata.

**Kontrola:** tri mjerenja osnovne postavke trebaju imati medijane unutar
±5 %. Veća razlika znači da su smetnje sistema prevelike za zaključke.

**Obrada:**

```powershell
Import-Csv results/e7_speed.csv | ForEach-Object {
    [pscustomobject]@{
        tok = $_.dataset
        N = $_.n_total
        w = $_.width
        d = $_.depth
        obrada_ms = [math]::Round(1000 * [double]$_.process_median_s, 1)
        najkrace_ms = [math]::Round(1000 * [double]$_.process_min_s, 1)
        najduze_ms = [math]::Round(1000 * [double]$_.process_max_s, 1)
        miliona_po_s = [math]::Round([double]$_.elements_per_second / 1e6, 2)
        ns_po_elementu = [math]::Round(1e9 * [double]$_.process_median_s / [double]$_.n_total, 1)
        top_k_us = [math]::Round(1e6 * [double]$_.top_k_median_s, 1)
    }
} | Format-Table *
```

**Rezultati** (medijana 5 ponavljanja; režim napajanja „Best performance"):

| tok | N | w | d | obrada | ns po elementu | miliona el./s | `top_k` |
|---|---|---|---|---|---|---|---|
| osnovni | 1.000.000 | 257 | 1 | 67,2 ms | 67,2 | 14,89 | 6,8 µs |
| osnovni | 1.000.000 | 257 | 2 | 97,8 ms | 97,8 | 10,22 | 9,6 µs |
| osnovni | 1.000.000 | 257 | 3 | 128,6 ms | 128,6 | 7,78 | 9,2 µs |
| osnovni | 1.000.000 | 257 | 5 | 177,2 ms | 177,2 | 5,64 | 7,0 µs |
| osnovni | 1.000.000 | 257 | 8 | 250,0 ms | 250,0 | 4,00 | 16,5 µs |
| osnovni | 1.000.000 | 257 | 10 | 300,4 ms | 300,4 | 3,33 | 13,0 µs |
| osnovni | 1.000.000 | 257 | 5 | 176,9 ms | 176,9 | 5,65 | 8,2 µs |
| osnovni | 1.000.000 | 4099 | 5 | 178,9 ms | 178,9 | 5,59 | 8,2 µs |
| osnovni | 1.000.000 | 65537 | 5 | 186,2 ms | 186,2 | 5,37 | 8,7 µs |
| osnovni | 1.000.000 | 1048583 | 5 | 228,5 ms | 228,5 | 4,38 | 10,5 µs |
| `n100000` | 100.000 | 257 | 5 | 17,9 ms | 179,0 | 5,59 | 4,4 µs |
| osnovni | 1.000.000 | 257 | 5 | 176,6 ms | 176,6 | 5,66 | 8,4 µs |
| `n10000000` | 10.000.000 | 257 | 5 | 1759,5 ms | 176,0 | 5,68 | 14,8 µs |

**Kontrola:** uspješna. Tri mjerenja osnovne postavke daju 177,2, 176,9 i
176,6 ms, razlika je 0,3 %. Unutar jednog mjerenja ponavljanja se
razlikuju za manje od 1 %.

**Tumačenje:**

1. **Potvrđeno: vrijeme raste približno linearno s dubinom.** Svaki novi
   red dodaje 25–31 ns po elementu, tj. dva heširanja ključa. `d = 10` je
   1,70 puta sporiji od `d = 5`. Produženjem niza do `d = 0` ostaje oko
   37 ns po elementu za petlju, heap i mapu kandidata.
2. **Potvrđeno: širina ne utiče na brzinu dok brojači staju u keš.** Za
   `w = 4099` vrijeme raste 1 %, a za `w = 65537` 5 %. Za `w = 1048583`
   brojači zauzimaju 40 MB, više od L3 keša, i vrijeme raste 29 %.
3. **Potvrđeno: propusnost ne zavisi od dužine toka.** Jedan element košta
   179, 177 i 176 ns za 100.000, 1.000.000 i 10.000.000 elemenata.
4. **Potvrđeno: `top_k` je zanemarivo brz.** Traje 4–17 µs, oko 10.000
   puta kraće od obrade toka.

**Zaključak:** uz osnovne parametre sistem obradi oko 5,6 miliona
elemenata u sekundi. Brzinu određuje uglavnom dubina, jer je heširanje
najskuplji dio, a širina tek kada brojači prestanu stati u keš.

## A2: jedno traženje u mapi kandidata

**Izmjena:** `process` je ranije za svaki ključ pozivao `contains`, a za
kandidata zatim i `increase_priority`. Oba poziva su pravila kopiju ključa
kao `std::string` i tražila ga u mapi. Sada `try_increase_priority` traži
ključ jednom, a mapa ga traži direktno po `string_view`, bez kopije.
Detalji su u ODLUKE.md.

**Kontrola ponašanja:** E5 je ponovljen s izmijenjenim kodom (120
pokretanja). CSV je jednak `e5_order.csv` u svim redovima. CTest prolazi
8/8 u Debug i Release buildu.

**Parametri:** isti kao u E7: iste postavke, isti računar, režim napajanja
„Best performance". Rezultati su u `a2_speed.csv`, a mjerenje prije izmjene
je `e7_speed.csv`.

**Komanda:** ista kao u E7, uz `--output results/a2_speed.csv`.

**Hipoteze** (zapisane prije mjerenja):

1. **Obrada je malo brža.** Ključ koji je već kandidat traži se jednom
   umjesto dva puta, a nijedan ključ se više ne kopira samo radi traženja.
   Heširanje u CMS-u, koje je najskuplji dio, ostaje isto. Za osnovnu
   postavku očekujemo uštedu od nekoliko nanosekundi po elementu, tj. 2–8 %.
2. **Ušteda je otprilike ista u nanosekundama za svaku postavku.** Izmjena
   ne zavisi od `d`, `w` ni `N`. Zato je u procentima najveća za `d = 1`,
   gdje je obrada najkraća, a najmanja za `d = 10`.

**Obrada:**

```powershell
$before = Import-Csv results/e7_speed.csv
$after = Import-Csv results/a2_speed.csv
0..($before.Count - 1) | ForEach-Object {
    $b = $before[$_]
    $a = $after[$_]
    $nsBefore = 1e9 * [double]$b.process_median_s / [double]$b.n_total
    $nsAfter = 1e9 * [double]$a.process_median_s / [double]$a.n_total
    [pscustomobject]@{
        tok = $a.dataset
        w = $a.width
        d = $a.depth
        ns_prije = [math]::Round($nsBefore, 1)
        ns_poslije = [math]::Round($nsAfter, 1)
        usteda_ns = [math]::Round($nsBefore - $nsAfter, 1)
        usteda_pct = [math]::Round(100 * ($nsBefore - $nsAfter) / $nsBefore, 1)
        najkrace_ms = [math]::Round(1000 * [double]$a.process_min_s, 1)
        najduze_ms = [math]::Round(1000 * [double]$a.process_max_s, 1)
    }
} | Format-Table *
```

**Rezultati** (ns po elementu, medijana 5 ponavljanja):

| tok | w | d | prije (E7) | poslije (A2) | ušteda |
|---|---|---|---|---|---|
| osnovni | 257 | 1 | 67,2 | 65,9 | 1,2 ns (1,8 %) |
| osnovni | 257 | 2 | 97,8 | 95,8 | 2,0 ns (2,1 %) |
| osnovni | 257 | 3 | 128,6 | 125,0 | 3,6 ns (2,8 %) |
| osnovni | 257 | 5 | 177,2 | 173,0 | 4,2 ns (2,4 %) |
| osnovni | 257 | 8 | 250,0 | 245,2 | 4,7 ns (1,9 %) |
| osnovni | 257 | 10 | 300,4 | 294,9 | 5,5 ns (1,8 %) |
| osnovni | 257 | 5 | 176,9 | 171,8 | 5,1 ns (2,9 %) |
| osnovni | 4099 | 5 | 178,9 | 173,6 | 5,3 ns (3,0 %) |
| osnovni | 65537 | 5 | 186,2 | 181,7 | 4,4 ns (2,4 %) |
| osnovni | 1048583 | 5 | 228,5 | 227,2 | 1,3 ns (0,6 %) |
| `n100000` | 257 | 5 | 179,0 | 174,2 | 4,8 ns (2,7 %) |
| osnovni | 257 | 5 | 176,6 | 173,6 | 3,0 ns (1,7 %) |
| `n10000000` | 257 | 5 | 176,0 | 171,0 | 5,0 ns (2,8 %) |

Ušteda je zaokružena iz neokruženih vrijednosti, pa se može razlikovati
za 0,1 ns od razlike prikazanih brojeva.

**Tumačenje:**

1. **Potvrđeno, na donjoj granici: obrada je malo brža.** Za osnovnu
   postavku, mjerenu tri puta, ušteda je 3,0–5,1 ns po elementu, u
   prosjeku oko 2,3 %. Obrada miliona elemenata traje oko 4 ms kraće.
2. **Nije potvrđeno: ušteda nije ista za svaku dubinu.** Raste s 1,2 ns
   za `d = 1` na 5,5 ns za `d = 10`, a u procentima je svuda oko 2 %.
   Izmjena ne dira CMS, pa ovakav obrazac upućuje na to da je dio razlike
   opšte ubrzanje cijelog programa. Mogući uzroci su različita sesija
   mjerenja i drugačiji raspored koda poslije ponovnog kompajliranja.
   Kontrola šuma iz E7 mjerila je razlike unutar jedne sesije, a ne
   između dvije.

**Zaključak:** izmjena daje stvarno, ali malo ubrzanje: kod radi strogo
manje posla, jedno traženje umjesto dva i bez kopiranja ključa. Izmjereno
je oko 2 %, ali se iz ovih mjerenja ne može razdvojiti koliko od toga
dolazi od izmjene, a koliko od razlike između sesija, pa je to gornja
procjena. Mali efekat je u skladu s E7: mapa kandidata je mali dio
vremena, a najskuplje je heširanje u CMS-u.

## Jedno heširanje po elementu

**Izmjena:** `CountMinSketch::update` sada vraća novu procjenu, jednaku
`estimate(key)` odmah poslije povećanja. `process` je ranije pozivao
`update` i zatim `estimate`, pa je svaki ključ heširao `2d` puta. Sada ga
hešira `d` puta. `estimate` ostaje zasebna metoda. Detalji su u ODLUKE.md.

**Kontrola ponašanja:** E5 je ponovljen s izmijenjenim kodom (120
pokretanja). CSV je jednak `e5_order.csv` u svim redovima. CTest prolazi
8/8 u Debug i Release buildu.

**Parametri:** isti kao u E7 i A2. Rezultati su u `update_speed.csv`, a
mjerenje prije ove izmjene je `a2_speed.csv`.

**Komanda:** ista kao u E7, uz `--output results/update_speed.csv`.

**Hipoteze** (zapisane prije mjerenja):

1. **Ušteda raste s dubinom.** Uklonjeno je jedno heširanje po redu, a
   jedno heširanje košta oko 12–15 ns (pola cijene reda iz E7). Očekujemo
   uštedu od oko `d × 12–15` ns po elementu: oko 12–15 ns za `d = 1` i oko
   120–150 ns za `d = 10`.
2. **Za osnovnu postavku obrada je oko 35–43 % brža.** Od oko 173 ns po
   elementu očekujemo oko 100–113 ns, tj. oko 9–10 miliona elemenata u
   sekundi umjesto oko 5,8 miliona.
3. **Uz `d = 5` ušteda u nanosekundama je otprilike ista za svaku širinu i
   dužinu toka.** Broj uklonjenih heširanja zavisi samo od `d`.

**Obrada:**

```powershell
$before = Import-Csv results/a2_speed.csv
$after = Import-Csv results/update_speed.csv
0..($before.Count - 1) | ForEach-Object {
    $b = $before[$_]
    $a = $after[$_]
    $nsBefore = 1e9 * [double]$b.process_median_s / [double]$b.n_total
    $nsAfter = 1e9 * [double]$a.process_median_s / [double]$a.n_total
    [pscustomobject]@{
        tok = $a.dataset
        w = $a.width
        d = $a.depth
        ns_prije = [math]::Round($nsBefore, 1)
        ns_poslije = [math]::Round($nsAfter, 1)
        usteda_ns = [math]::Round($nsBefore - $nsAfter, 1)
        usteda_pct = [math]::Round(100 * ($nsBefore - $nsAfter) / $nsBefore, 1)
        miliona_po_s = [math]::Round([double]$a.elements_per_second / 1e6, 2)
        najkrace_ms = [math]::Round(1000 * [double]$a.process_min_s, 1)
        najduze_ms = [math]::Round(1000 * [double]$a.process_max_s, 1)
    }
} | Format-Table *
```

**Rezultati** (ns po elementu, medijana 5 ponavljanja):

| tok | w | d | prije (A2) | poslije | ušteda | miliona el./s |
|---|---|---|---|---|---|---|
| osnovni | 257 | 1 | 65,9 | 53,5 | 12,5 ns (18,9 %) | 18,70 |
| osnovni | 257 | 2 | 95,8 | 69,0 | 26,9 ns (28,0 %) | 14,50 |
| osnovni | 257 | 3 | 125,0 | 81,3 | 43,7 ns (35,0 %) | 12,30 |
| osnovni | 257 | 5 | 173,0 | 107,8 | 65,2 ns (37,7 %) | 9,27 |
| osnovni | 257 | 8 | 245,2 | 147,6 | 97,6 ns (39,8 %) | 6,77 |
| osnovni | 257 | 10 | 294,9 | 174,7 | 120,3 ns (40,8 %) | 5,73 |
| osnovni | 257 | 5 | 171,8 | 109,4 | 62,4 ns (36,3 %) | 9,14 |
| osnovni | 4099 | 5 | 173,6 | 108,5 | 65,2 ns (37,5 %) | 9,22 |
| osnovni | 65537 | 5 | 181,7 | 113,0 | 68,7 ns (37,8 %) | 8,85 |
| osnovni | 1048583 | 5 | 227,2 | 155,6 | 71,5 ns (31,5 %) | 6,43 |
| `n100000` | 257 | 5 | 174,2 | 110,2 | 64,0 ns (36,7 %) | 9,07 |
| osnovni | 257 | 5 | 173,6 | 109,1 | 64,5 ns (37,1 %) | 9,16 |
| `n10000000` | 257 | 5 | 171,0 | 107,6 | 63,4 ns (37,1 %) | 9,30 |

**Tumačenje:**

1. **Potvrđeno: ušteda raste s dubinom.** Svaki red uštedi 12,0–14,6 ns,
   koliko košta jedno heširanje: ukupno 12,5 ns za `d = 1` i 120,3 ns za
   `d = 10`. Razlika između sesija bi ubrzala sve za isti procenat, a ne u
   koracima po broju redova, pa ubrzanje dolazi od izmjene.
2. **Potvrđeno: osnovna postavka je oko 37 % brža.** U tri mjerenja
   ušteda je 36,3–37,7 %, a jedan element košta 108–109 ns umjesto oko
   173 ns. Sistem obradi 9,1–9,3 miliona elemenata u sekundi.
3. **Potvrđeno: uz `d = 5` ušteda je otprilike ista za svaku širinu i
   dužinu toka.** Iznosi 63,4–64,5 ns za tri dužine toka i 65,2–71,5 ns za
   četiri širine. Za `w = 1048583` je u procentima najmanja (31,5 %), jer
   dio vremena odlazi na čekanje memorije, koje izmjena ne mijenja.

**Zaključak:** uklanjanje drugog heširanja ubrzalo je obradu za oko 37 %,
a rezultati su ostali identični. Zajedno s A2 osnovna postavka je prešla s
177 ns (E7) na oko 108 ns po elementu, tj. s 5,6 na 9,2 miliona elemenata
u sekundi. Ovo potvrđuje nalaz E7 da je heširanje najskuplji dio obrade.
