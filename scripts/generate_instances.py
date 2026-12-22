"""
Generator slucajnih CPMP instanci po pravilu iz rada Stefanello i dr. (2014), sekcija 4:
    - koordinate cvorova: slucajni celi brojevi, uniformno iz [0, 1000] x [0, 1000]
    - potraznja q_i:      slucajni ceo broj, uniformno iz [1, 100]
    - kapacitet (isti za sve medijane):  Q = ceil( sum(q) / (p * r) ),  r uniformno iz [0.8, 0.9]
    - udaljenost:         odsecena euklidska, floor(sqrt(dx^2 + dy^2))

r < 1 znaci da je ukupni kapacitet p*Q za 11-25% veci od ukupne potraznje:
problem je dopustiv, ali je kapacitet i dalje stvarno ogranicenje.

Svaka instanca ima svoj seed (izveden iz osnovnog seed-a, n i p), pa se
generisanje moze tacno ponoviti.

Primeri:
    python generate_instances.py --out ..\\instances\\srednje --n 150 200 250 300 --p 10 15 20 25 30
    python generate_instances.py --out ..\\instances\\velike  --n 400 500 600 800 --p 20 30 40 50 60

Izlaz: fajlovi gen_n150_p10.txt, ... u zajednickom formatu + parametri.csv
"""

import argparse
import csv
import math
import os
import random


def generate(n, p, seed, rmin=0.8, rmax=0.9): 
    rng = random.Random(seed)
    xs = [rng.randint(0, 1000) for _ in range(n)]
    ys = [rng.randint(0, 1000) for _ in range(n)]
    qs = [rng.randint(1, 100) for _ in range(n)]
    r = rng.uniform(rmin, rmax) 
    cap = math.ceil(sum(qs) / (p * r))
    return xs, ys, qs, cap, r


def write_instance(path, n, p, xs, ys, qs, cap):
    with open(path, "w") as f:
        f.write(f"{n} {p}\n")
        f.write(" ".join(map(str, qs)) + "\n")
        f.write(" ".join([str(cap)] * n) + "\n")
        for i in range(n):
            row = (math.floor(math.hypot(xs[i] - xs[j], ys[i] - ys[j])) for j in range(n))
            f.write(" ".join(map(str, row)) + "\n")
        f.write("777\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True, help="izlazni folder (npr. ..\\instances\\srednje)")
    ap.add_argument("--n", type=int, nargs="+", required=True, help="broj cvorova")
    ap.add_argument("--p", type=int, nargs="+", required=True, help="broj medijana")
    ap.add_argument("--seed", type=int, default=2026, help="osnovni seed")
    ap.add_argument("--rmin", type=float, default=0.8)
    ap.add_argument("--rmax", type=float, default=0.9)
    args = ap.parse_args()

    os.makedirs(args.out, exist_ok=True)
    rows = []
    for n in args.n:
        for p in args.p:
            if p >= n:
                continue
            seed = args.seed * 1_000_003 + n * 1_009 + p
            xs, ys, qs, cap, r = generate(n, p, seed, args.rmin, args.rmax)
            name = f"gen_n{n}_p{p}"
            write_instance(os.path.join(args.out, name + ".txt"), n, p, xs, ys, qs, cap)
            rows.append([name, n, p, cap, round(r, 4), sum(qs), seed])
            print(f"{name}: n={n}, p={p}, Q={cap}, r={r:.3f}, sum(q)={sum(qs)}")

    with open(os.path.join(args.out, "parametri.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["instanca", "n", "p", "Q", "r", "ukupna_potraznja", "seed"])
        w.writerows(rows)
    print(f"\nUkupno {len(rows)} instanci u {args.out}")


if __name__ == "__main__":
    main()
