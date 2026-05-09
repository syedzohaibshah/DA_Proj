#!/usr/bin/env python3
"""
Read results/results.csv and print filled LaTeX table cells for the report.
Run after run_benchmarks.sh completes.
"""

import csv
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).parent.parent
CSV = ROOT / "results" / "results.csv"

if not CSV.exists():
    print("results/results.csv not found. Run scripts/run_benchmarks.sh first.", file=sys.stderr)
    sys.exit(1)

# --- Load data ---
rows = []
with open(CSV) as f:
    reader = csv.DictReader(f)
    for row in reader:
        rows.append(row)

# Group: (algo, dataset, min_sup) -> list of elapsed_ms
times = defaultdict(list)
mem   = defaultdict(list)
freq  = defaultdict(lambda: None)
cands = defaultdict(lambda: None)
maxlv = defaultdict(lambda: None)

for r in rows:
    # Normalize dataset to bare name (strip path + .dat)
    ds_name = Path(r["dataset"]).stem
    # Normalize min_sup to 2 decimal places to match lookup strings (0.8 -> "0.80")
    sup_str = f"{float(r['min_sup']):.2f}"
    key = (r["algo"], ds_name, sup_str)
    if r["elapsed_ms"] == "TIMEOUT":
        times[key].append(None)
    else:
        times[key].append(float(r["elapsed_ms"]))
        mem[key].append(float(r["peak_mem_mb"]))
        freq[key] = r["freq_itemsets"]
        cands[key] = r["candidates"]
        maxlv[key] = r["max_level"]

def mean_ms(key):
    vals = [v for v in times[key] if v is not None]
    if not vals:
        return "TIMEOUT"
    return f"{sum(vals)/len(vals):.1f}"

def mean_mem(key):
    vals = mem[key]
    if not vals:
        return "NA"
    return f"{sum(vals)/len(vals):.1f}"

ALGOS   = ["apriori", "zhang", "vertical", "parallel"]
ALGO_LBL = {"apriori": "Apriori", "zhang": "Zhang et al.",
             "vertical": "Vertical", "parallel": "Parallel"}

print("=" * 60)
print("EXECUTION TIME (ms) — CHESS")
print("=" * 60)
sups = ["0.70","0.75","0.80","0.85","0.90"]
hdr = f"{'Algorithm':<15}" + "".join(f"  {s:>8}" for s in sups)
print(hdr)
for a in ALGOS:
    row = f"{ALGO_LBL[a]:<15}"
    for s in sups:
        row += f"  {mean_ms((a,'chess',s)):>8}"
    print(row)

print()
print("=" * 60)
print("EXECUTION TIME (ms) — CONNECT")
print("=" * 60)
sups = ["0.97","0.98","0.99"]
hdr = f"{'Algorithm':<15}" + "".join(f"  {s:>8}" for s in sups)
print(hdr)
for a in ALGOS:
    row = f"{ALGO_LBL[a]:<15}"
    for s in sups:
        row += f"  {mean_ms((a,'connect',s)):>8}"
    print(row)

print()
print("=" * 60)
print("EXECUTION TIME (ms) — ACCIDENTS")
print("=" * 60)
sups = ["0.60","0.70","0.80","0.90","0.95"]
hdr = f"{'Algorithm':<15}" + "".join(f"  {s:>8}" for s in sups)
print(hdr)
for a in ALGOS:
    row = f"{ALGO_LBL[a]:<15}"
    for s in sups:
        row += f"  {mean_ms((a,'accidents',s)):>8}"
    print(row)

print()
print("=" * 60)
print("PEAK MEMORY (MB) — representative thresholds")
print("=" * 60)
for ds, sup in [("chess","0.80"), ("connect","0.99"), ("accidents","0.80")]:
    print(f"\n  {ds} @ {sup}")
    for a in ALGOS:
        print(f"    {ALGO_LBL[a]:<15} {mean_mem((a,ds,sup)):>8} MB")

print()
print("=" * 60)
print("FREQUENT ITEMSETS & CANDIDATES — CHESS @ 0.80")
print("=" * 60)
for a in ALGOS:
    key = (a,"chess","0.80")
    print(f"  {ALGO_LBL[a]:<15}  freq={freq[key]}  cands={cands[key]}  levels={maxlv[key]}")

print()
print("=" * 60)
print("SPEEDUP OVER APRIORI")
print("=" * 60)
for ds, sup in [("chess","0.80"), ("connect","0.99"), ("accidents","0.80")]:
    base = times[("apriori", ds, sup)]
    base_vals = [v for v in base if v is not None]
    if not base_vals:
        print(f"  {ds} @ {sup}: Apriori TIMEOUT — skip")
        continue
    base_mean = sum(base_vals) / len(base_vals)
    print(f"\n  {ds} @ {sup}  (Apriori baseline = {base_mean:.1f} ms)")
    for a in ["zhang","vertical","parallel"]:
        vals = [v for v in times[(a, ds, sup)] if v is not None]
        if not vals:
            print(f"    {ALGO_LBL[a]:<15}  TIMEOUT")
            continue
        speedup = base_mean / (sum(vals)/len(vals))
        print(f"    {ALGO_LBL[a]:<15}  {speedup:5.1f}x")
