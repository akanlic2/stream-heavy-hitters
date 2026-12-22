# Rezultati eksperimenata

CSV datoteke pravi program `stream_hh_eval`. Upute za pokretanje su u
glavnom [README-u](../README.md). Jedan red je jedno pokretanje programa.

Pitanja, hipoteze, tačne komande i tumačenje svakog eksperimenta su u
[EKSPERIMENTI.md](EKSPERIMENTI.md). Datoteke `a2_speed.csv` i
`update_speed.csv` imaju kolone mjerenja brzine; porede se s
`e7_speed.csv`, red po red.

## Pravila

- Jedna datoteka po eksperimentu, npr. `e1_width.csv`.
- Probna pokretanja ne idu ovdje, nego u `build-release/`.
- Program dopisuje redove. Prije ponavljanja eksperimenta obriši njegov CSV.
- Ulazni tokovi se ne čuvaju u gitu.
- Za brzinu se koriste samo redovi u kojima je `build_type` jednak `release`.

Separator je zarez, a decimalni znak tačka. Relativne greške i recall su
razlomci: 0.9 znači 90 %.

## Zajedničke kolone

| Kolona | Značenje |
|---|---|
| `dataset` | ime ulazne datoteke bez ekstenzije |
| `seed` | seed heš funkcija |
| `k` | veličina Top-K liste |
| `m` | najveći broj kandidata u heapu |
| `width`, `depth` | dimenzije CMS-a, `w` i `d` |
| `max_key_length` | najveća dužina ključa u bajtovima |
| `n_total` | ukupan broj elemenata toka, `N` |

## Tačnost (`--mode accuracy`)

| Kolona | Značenje |
|---|---|
| `n_distinct` | broj različitih ključeva |
| `epsilon`, `delta` | `e / w` i `e^(-d)` |
| `mean_absolute_error` | prosječna greška procjene po različitim ključevima |
| `max_absolute_error` | najveća greška procjene |
| `keys_over_error_bound` | broj ključeva s greškom većom od `epsilon * N` |
| `heavy_keys` | broj teških ključeva, tj. onih s `f >= f_K` |
| `mean_relative_error_heavy` | prosječna relativna greška teških ključeva |
| `max_relative_error_heavy` | najveća relativna greška teških ključeva |
| `recall_at_k` | Recall@K našeg sistema (CMS i heap) |
| `oracle_recall_at_k` | Recall@K kada se po CMS procjeni rangiraju svi ključevi |
| `cms_bytes` | brojači i koeficijenti CMS-a |
| `candidates_bytes_lb` | kandidati, donja granica |
| `exact_bytes_lb` | egzaktno brojanje, donja granica |

## Brzina (`--mode speed`)

| Kolona | Značenje |
|---|---|
| `repeats` | broj ponavljanja |
| `build_type` | `release` ili `debug` |
| `process_median_s` | medijana vremena obrade cijelog toka, u sekundama |
| `process_min_s`, `process_max_s` | najkraće i najduže vrijeme |
| `elements_per_second` | `n_total / process_median_s` |
| `top_k_median_s` | medijana vremena jednog poziva `top_k`, u sekundama |

Tačne definicije metrika su u [ODLUKE.md](../ODLUKE.md), odjeljak 11.
