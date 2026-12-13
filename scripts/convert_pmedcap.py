"""
Konvertuje OR-Library fajl pmedcap1.txt (Osman & Christofides, cpmp01-cpmp20)
u zajednicki format instanci koji cita C++ program.

Ulazni format (pmedcap1.txt):
    20                       <- broj problema
    1 713                    <- redni broj problema, najbolje poznato (optimalno) resenje
    50 5 120                 <- n, p, kapacitet Q (isti za sve medijane)
    1 2 62 3                 <- i, x_i, y_i, q_i   (n redova)
    ...

Izlazni format (jedan fajl po instanci, npr. instances/male/cpmp01.txt):
    n p
    q_1 q_2 ... q_n          <- potraznje
    Q_1 Q_2 ... Q_n          <- kapaciteti
    d_11 d_12 ... d_1n       <- matrica udaljenosti, n redova
    ...
    777                      <- kontrolni broj

Udaljenost je ODSECENA (truncated) euklidska, floor(sqrt(dx^2 + dy^2)),
kao u radu Stefanello i dr. (2014) - samo tako se dobijaju optimumi iz Tabele 2.

Pokretanje:
    python convert_pmedcap.py pmedcap1.txt ../instances/male
Pored instanci pravi i bks.csv (ime, n, p, Q, optimum iz OR-Library).
"""

import csv
import math
import os
import sys


def read_tokens(path):
    with open(path) as f:
        return f.read().split()


def convert(in_path, out_dir):
    tokens = read_tokens(in_path)
    pos = 0

    def nxt():
        nonlocal pos
        val = tokens[pos]
        pos += 1
        return val

    os.makedirs(out_dir, exist_ok=True)
    num_problems = int(nxt())
    bks_rows = []

    for _ in range(num_problems):
        prob_id = int(nxt())
        best_known = int(nxt())
        n, p, cap = int(nxt()), int(nxt()), int(nxt())

        xs, ys, qs = [], [], []
        for k in range(n):
            idx = int(nxt())
            if idx != k + 1:
                raise ValueError(f"Problem {prob_id}: ocekivan cvor {k + 1}, procitan {idx}")
            xs.append(int(nxt()))
            ys.append(int(nxt()))
            qs.append(int(nxt()))

        if sum(qs) > p * cap:
            raise ValueError(f"Problem {prob_id}: ukupna potraznja veca od ukupnog kapaciteta")

        name = f"cpmp{prob_id:02d}"
        out_path = os.path.join(out_dir, name + ".txt")
        with open(out_path, "w") as f:
            f.write(f"{n} {p}\n")
            f.write(" ".join(map(str, qs)) + "\n")
            f.write(" ".join([str(cap)] * n) + "\n")
            for i in range(n):
                row = (
                    math.floor(math.hypot(xs[i] - xs[j], ys[i] - ys[j]))
                    for j in range(n)
                )
                f.write(" ".join(map(str, row)) + "\n")
            f.write("777\n")

        bks_rows.append([name, n, p, cap, best_known])
        print(f"{name}: n={n}, p={p}, Q={cap}, optimum={best_known} -> {out_path}")

    if pos != len(tokens):
        print(f"UPOZORENJE: ostalo {len(tokens) - pos} neprocitanih vrednosti na kraju fajla")

    with open(os.path.join(out_dir, "bks.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["instanca", "n", "p", "Q", "optimum"])
        w.writerows(bks_rows)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        print("Upotreba: python convert_pmedcap.py pmedcap1.txt izlazni_folder")
        sys.exit(1)
    convert(sys.argv[1], sys.argv[2])
