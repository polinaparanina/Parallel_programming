#!/usr/bin/env python3
"""results/results.csv -> results/summary.md + speedup_*.png, efficiency_*.png.
Время точки = медиана по повторам. Ускорение S = T(1)/T(p) той же реализации;
для omp/pthr дополнительно S_seq = T_seq/T(p)."""
import csv, os, sys
from collections import defaultdict
from statistics import median
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
csvp = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "results", "results.csv")
res = os.path.dirname(os.path.abspath(csvp))
data = defaultdict(list)
size = {}
for r in csv.DictReader(open(csvp)):
    data[(r["impl"], int(r["p"]))].append(float(r["time"]))
    size[r["impl"]] = (r["Nx"], r["Nt"])
T = {k: median(v) for k, v in data.items()}
impls = sorted({k[0] for k in T if k[0] != "seq"})
tseq = T.get(("seq", 1))

lines = []
groups = {"threads": [i for i in impls if i in ("omp", "pthr")],
          "mpi": [i for i in impls if i.startswith("mpi")]}
for g, names in groups.items():
    if not names:
        continue
    fig1, ax1 = plt.subplots(figsize=(6, 4)); fig2, ax2 = plt.subplots(figsize=(6, 4))
    pmax = 1
    for n in names:
        ps = sorted(p for (i, p) in T if i == n)
        if (n, 1) not in T:
            continue
        pmax = max(pmax, ps[-1])
        t1 = T[(n, 1)]
        S = [t1 / T[(n, p)] for p in ps]
        ax1.plot(ps, S, "o-", label=n); ax2.plot(ps, [s / p for s, p in zip(S, ps)], "o-", label=n)
        lines += [f"\n**{n}** (Nx={size[n][0]}, Nt={size[n][1]})\n",
                  "| p | T, с | S=T1/Tp | E=S/p |" + (" S_seq |" if tseq and g == "threads" else ""),
                  "|--:|--:|--:|--:|" + ("--:|" if tseq and g == "threads" else "")]
        for p, s in zip(ps, S):
            lines.append(f"| {p} | {T[(n, p)]:.4f} | {s:.2f} | {s / p:.2f} |"
                         + (f" {tseq / T[(n, p)]:.2f} |" if tseq and g == "threads" else ""))
    ax1.plot([1, pmax], [1, pmax], "k--", lw=.8, label="идеал")
    ax1.set(xlabel="p", ylabel="ускорение", title=f"Ускорение ({g})"); ax1.grid(); ax1.legend()
    ax2.axhline(1, color="k", ls="--", lw=.8)
    ax2.set(xlabel="p", ylabel="эффективность", title=f"Эффективность ({g})"); ax2.grid(); ax2.legend()
    fig1.tight_layout(); fig1.savefig(os.path.join(res, f"speedup_{g}.png"), dpi=150)
    fig2.tight_layout(); fig2.savefig(os.path.join(res, f"efficiency_{g}.png"), dpi=150)
if tseq:
    lines.insert(0, f"seq: T={tseq:.4f} с (Nx={size['seq'][0]}, Nt={size['seq'][1]})")
open(os.path.join(res, "summary.md"), "w").write("\n".join(lines) + "\n")
print("\n".join(lines))
