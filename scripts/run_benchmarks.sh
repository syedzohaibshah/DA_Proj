#!/usr/bin/env bash
# Benchmark: apriori vs datid (DATID from Fernandez-Basso et al., Cluster Computing 2024)
# 3 reps per (algo, dataset, sup), output to results/results.csv
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$HERE/.."
BIN="$ROOT/build/fim_bench"
DATA="$ROOT/data"
RESULTS="$ROOT/results"
mkdir -p "$RESULTS"

REPS=3
TIMEOUT_SEC=300
OUT="$RESULTS/results.csv"

# Support thresholds per dataset.
# Connect is extremely dense — 80% produces exponential candidates and
# will timeout; we use 90/95/99 for it to keep runtimes meaningful.
sup_for() {
    case "$1" in
        chess)     echo "0.80 0.90 0.95" ;;
        connect)   echo "0.90 0.95 0.99" ;;
        accidents) echo "0.80 0.90 0.95" ;;
    esac
}

echo "algo,dataset,min_sup,run,elapsed_ms,peak_mem_mb,freq_itemsets,candidates,max_level" > "$OUT"

for ds in chess connect accidents; do
    DAT="$DATA/$ds.dat"
    [ -f "$DAT" ] || { echo "[skip] $DAT not found"; continue; }

    for algo in apriori datid; do
        for sup in $(sup_for "$ds"); do
            for run in 1 2 3; do
                TMPFILE=$(mktemp)
                set +e
                timeout "$TIMEOUT_SEC" "$BIN" "$algo" "$DAT" "$sup" \
                    2>/dev/null > "$TMPFILE"
                RET=$?
                set -e

                if [ "$RET" -eq 124 ]; then
                    echo "${algo},${ds},${sup},${run},TIMEOUT,NA,NA,NA,NA" >> "$OUT"
                    echo "[timeout] $algo $ds sup=$sup run=$run"
                else
                    LINE=$(tail -1 "$TMPFILE")
                    printf '%s' "$LINE" | awk -v run="$run" \
                        'BEGIN{FS=",";OFS=","}{print $1,$2,$3,run,$4,$5,$6,$7,$8}' >> "$OUT"
                    echo "[done] $algo $ds sup=$sup run=$run  $(echo "$LINE" | cut -d, -f4)ms"
                fi
                rm -f "$TMPFILE"
            done
        done
    done
done

echo ""
echo "Results written to $OUT"
echo "Total runs: $(( $(wc -l < "$OUT") - 1 ))"
