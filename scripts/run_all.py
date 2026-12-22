"""
Pusta CPLEX model (cpmp.exe) redom na svim instancama jedne ili vise grupa.

Struktura foldera (u odnosu na koren projekta):
    instances/male/*.txt
    instances/srednje/*.txt
    instances/velike/*.txt
    rezultati/<grupa>_<formulacija>.csv        <- pravi skripta
    rezultati/resenja/                          <- .sol i .log fajlovi

Primeri:
    python run_all.py --exe ..\\x64\\Release\\cpmp.exe --grupe male
    python run_all.py --exe ..\\x64\\Release\\cpmp.exe --grupe male srednje velike
    python run_all.py --exe ..\\x64\\Release\\cpmp.exe --grupe male --bez4
    python run_all.py --exe ..\\x64\\Release\\cpmp.exe --grupe male --tl 60   (brza proba)

Instance koje vec postoje u CSV-u se preskacu, pa skripta moze da se prekine
i ponovo pokrene bez gubljenja vec dobijenih rezultata.
Instance se pustaju JEDNA PO JEDNA, da merenje vremena bude posteno.
"""

import argparse
import csv
import os
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def done_instances(csv_path):
    if not os.path.exists(csv_path):
        return set()
    with open(csv_path, newline="") as f:
        return {row["instanca"] for row in csv.DictReader(f)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True, help="putanja do cpmp.exe")
    ap.add_argument("--grupe", nargs="+", default=["male", "srednje", "velike"])
    ap.add_argument("--bez4", action="store_true", help="formulacija bez ogranicenja (4)")
    ap.add_argument("--tl", type=float, default=7200, help="vremensko ogranicenje u sekundama")
    ap.add_argument("--threads", type=int, default=4)
    ap.add_argument("--pauza", type=int, default=0, help="sekunde odmora posle svake instance")
    args = ap.parse_args()

    exe = os.path.abspath(args.exe)
    if not os.path.exists(exe):
        sys.exit(f"Ne postoji: {exe}")

    form = "bez4" if args.bez4 else "sa4"
    out_dir = os.path.join(ROOT, "rezultati")
    sol_dir = os.path.join(out_dir, "resenja")
    os.makedirs(sol_dir, exist_ok=True)

    for grupa in args.grupe:
        inst_dir = os.path.join(ROOT, "instances", grupa)
        files = sorted(f for f in os.listdir(inst_dir) if f.endswith(".txt"))
        csv_path = os.path.join(out_dir, f"{grupa}_{form}.csv")
        done = done_instances(csv_path)

        print(f"\n=== Grupa {grupa}: {len(files)} instanci, vec uradjeno {len(done)} ===")
        for k, fname in enumerate(files, 1):
            name = os.path.splitext(fname)[0]
            if name in done:
                print(f"[{k}/{len(files)}] {name}: preskacem (vec u CSV-u)")
                continue

            cmd = [exe, os.path.join(inst_dir, fname),
                   "--tl", str(args.tl), "--threads", str(args.threads),
                   "--out", csv_path, "--dir", sol_dir]
            if args.bez4:
                cmd.append("--bez4")

            print(f"[{k}/{len(files)}] {name} ... {time.strftime('%H:%M:%S')}", flush=True)
            t0 = time.time()
            try:
                # dodatnih 30 min rezerve, za slucaj da se proces zaglavi
                subprocess.run(cmd, timeout=args.tl + 1800)
            except subprocess.TimeoutExpired:
                print(f"   {name}: proces prekinut (zaglavio se)")
            print(f"   gotovo za {time.time() - t0:.1f} s")
            if args.pauza > 0:
                print(f"   pauza {args.pauza} s (hladjenje)", flush=True)
                time.sleep(args.pauza)


if __name__ == "__main__":
    main()
