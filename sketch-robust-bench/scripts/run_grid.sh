#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p results
if [ ! -f results/aliases.bin ]; then
  ./bench precompute results/aliases.bin 65536 8 2000 | tee results/precompute.csv
fi
if [ ! -f results/aliases_wide.bin ]; then
  ./bench precompute results/aliases_wide.bin 131072 8 2000 | tee -a results/precompute.csv
fi
seq 0 15 | xargs -P 8 -I{} ./bench run {} results/runs_seed{}.csv results/aliases.bin
head -n 1 results/runs_seed0.csv > results/runs.csv
for f in results/runs_seed*.csv; do tail -n +2 "$f" >> results/runs.csv; done
./bench throughput results/throughput.csv
