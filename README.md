# Matheuristics for the capacitated p-median problem

## Problem

Dato je n čvorova sa potražnjom q_i i matrica udaljenosti d_ij. Treba izabrati p medijana (centara opsluživanja) među samim čvorovima i svaki čvor dodeliti tačno jednoj medijani tako da:

- ukupna potražnja dodeljena medijani j ne prelazi njen kapacitet Q_j,
- ukupna udaljenost čvorova do njihovih medijana bude minimalna.

Model (prema Stefanello, de Araújo, Müller, 2014), x_ij = 1 ako je čvor i dodeljen medijani j, a x_jj = 1 ako je j medijana:

```
(1) min  Σ_i Σ_j d_ij x_ij
(2) Σ_j x_jj = p
(3) Σ_j x_ij = 1                 za svako i
(4) x_ij ≤ x_jj                  za svako i, j
(5) Σ_i q_i x_ij ≤ Q_j x_jj      za svako j
(6) x_ij ∈ {0, 1}
```

Ograničenje (4) je matematički suvišno (posledica je (5)), ali pooštrava LP relaksaciju. Program može da reši model i bez njega (opcija `--bez4`), radi poređenja.

## Struktura repozitorijuma

```
src/main.cpp                    CPLEX model, učitavanje instance, validator, upis rezultata
scripts/convert_pmedcap.py      OR-Library pmedcap1.txt → format ovog projekta (+ bks.csv)
scripts/generate_instances.py   generisanje slučajnih instanci
scripts/run_all.py              pokretanje svih instanci jedne grupe redom
instances/male|srednje|velike/  instance po grupama
rezultati/                      CSV sa rezultatima (<grupa>_<sa4|bez4>.csv)
cpmp_cplex/                     Visual Studio 2022 projekat
```

## Format instance

```
n p
q_1 ... q_n
Q_1 ... Q_n
d_11 ... d_1n
...
d_n1 ... d_nn
777
```

Broj `777` na kraju služi kao provera da je fajl ispravno učitan.

## Instance

- **Male:** cpmp01–cpmp20 (Osman i Christofides, 1994; OR-Library `pmedcap1`), n = 50 / p = 5 i n = 100 / p = 10. Udaljenost je odsečena euklidska, ⌊√(dx² + dy²)⌋, jer se samo tako dobijaju optimumi iz literature.
- **Srednje:** generisane instance, n ∈ {150, 200, 250, 300}, p ∈ {10, 15, 20, 25, 30}.
- **Velike:** [dopuniti]

Generisanje prati pravilo iz rada Stefanello i dr. (2014): koordinate u [0, 1000]², q_i ∈ [1, 100], kapacitet Q = ⌈Σq / (p·r)⌉ uz r ∈ [0,8; 0,9], odsečena euklidska udaljenost i fiksan seed (ponovljivo).

## Zahtevi

- Windows, x64
- **IBM ILOG CPLEX Optimization Studio 22.2** (akademska licenca)
- Visual Studio 2022 sa „Desktop development with C++" (samo za prevođenje)
- Python 3 (samo za skripte)

## Prevođenje

Otvoriti `cpmp_cplex/cpmp_cplex.sln` i izabrati konfiguraciju **Release | x64**. Projekat očekuje CPLEX u `C:\Program Files\IBM\ILOG\CPLEX_Studio222`. Ako je instaliran drugde, treba promeniti putanje u:

- C/C++ → Additional Include Directories: `cplex\include` i `concert\include`
- Linker → Additional Library Directories: `cplex\lib\x64_windows_msvc14\stat_mda` i `concert\lib\x64_windows_msvc14\stat_mda`
- Linker → Additional Dependencies: `cplex2220.lib; ilocplex.lib; concert.lib`
- Preprocessor: `IL_STD`, Runtime Library: `/MD`

## Pokretanje

Izvršnoj verziji treba `cplex2220.dll`. On dolazi uz instaliran CPLEX (`...\CPLEX_Studio222\cplex\bin\x64_win64`) i nije deo ovog repozitorijuma.

```
cpmp_cplex.exe instanca.txt [--bez4] [--tl 7200] [--threads 4] [--out rezultati.csv] [--dir resenja]
```

| Opcija | Značenje | Podrazumevano |
|---|---|---|
| `--bez4` | rešava model bez ograničenja (4) | isključeno |
| `--tl` | vremenski limit u sekundama | 7200 |
| `--threads` | broj niti | 4 |
| `--out` | CSV u koji se dopisuje rezultat | |
| `--dir` | folder za `.sol` i `.log` fajlove (mora postojati) | |

Cela grupa instanci (preskaču se već rešene):

```
python scripts\run_all.py --exe cpmp_cplex\x64\Release\cpmp_cplex.exe --grupe male
python scripts\run_all.py --exe cpmp_cplex\x64\Release\cpmp_cplex.exe --grupe male --bez4
```

Generisanje instanci:

```
python scripts\convert_pmedcap.py pmedcap1.txt instances\male
python scripts\generate_instances.py --out instances\srednje --n 150 200 250 300 --p 10 15 20 25 30
```

## Rezultati

Za svaku instancu se beleži: status, vrednost rešenja, donja granica, gap (%), vreme (s), broj simpleks iteracija i broj čvorova stabla grananja. Kolone CSV-a:

```
instanca,n,p,formulacija,status,rezultat,donja_granica,gap_proc,vreme_s,iteracije,cvorovi,validno
```

Status može biti: `optimalno`, `dopustivo` (optimalnost nije dokazana u zadatom vremenu), `nema_dopustivog`, `nedopustivo`, `nema_memorije` ili `greska`. Vreme je stvarno (wall-clock) vreme rada CPLEX-a sa 4 niti. Svako rešenje proverava nezavisan validator (tačno p medijana, svaki čvor dodeljen jednoj medijani, poštovani kapaciteti, ponovo izračunata vrednost funkcije cilja).

Parametri CPLEX-a: vremenski limit 2 h, MIPGap = 0, stablo pretrage se po potrebi čuva na disku (`MIP Strategy File = 3`).

## Literatura

- M. Stefanello, O. C. B. de Araújo, F. M. Müller (2014). *Matheuristics for the capacitated p-median problem.* International Transactions in Operational Research.
- I. H. Osman, N. Christofides (1994). *Capacitated clustering problems by hybrid simulated annealing and tabu search.* International Transactions in Operational Research, 1(3), 317–336.
- J. E. Beasley. *OR-Library.* http://people.brunel.ac.uk/~mastjjb/jeb/orlib/
