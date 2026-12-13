# Sketch Robustness Benchmark

Repository: https://github.com/Abdihamitov/The-Cost-of-a-False-Heavy-Hitter

Clone: `git clone https://github.com/Abdihamitov/The-Cost-of-a-False-Heavy-Hitter.git`

A reproducible C++20 benchmark for poisoning attacks on sketch-based DDoS detection.

The benchmark implements Count-Min Sketch, conservative update, CountSketch, and HeavyKeeper, and compares them with keyed hashing, exact verification, an 8x-memory CMS, and exact counting. It runs four attack families at nine injection budgets over sixteen seeds and writes one CSV row per run.

## Layout

```
include/sketches/   sketch implementations and the candidate tracker
include/attacker.hpp alias construction and attack stream generation
src/bench.cpp       experiment driver
tests/              property tests for the monotonicity lemma
python/             analysis and plotting scripts
configs/main.yaml   benchmark parameters
scripts/run_grid.sh full reproduction script
results/            raw CSV, summary CSV, and alias tables
paper/figures/      figures generated from the summary CSV
```

## Build

```
g++ -O3 -march=native -std=c++20 -Iinclude src/bench.cpp -o bench
```

No external libraries are required.

## Run

```
./bench precompute results/aliases.bin 65536 8 2000
./bench precompute results/aliases_wide.bin 131072 8 2000
seq 0 15 | xargs -P 8 -I{} ./bench run {} results/runs_seed{}.csv results/aliases.bin
./bench hkprobe results/hkprobe.csv
./bench throughput results/throughput.csv
python3 python/analyze.py
python3 python/plots.py
```

The full grid takes about six minutes on a six-core machine. The alias precomputation takes about three minutes. `scripts/run_grid.sh` runs the whole sequence.

## Tests

```
g++ -O2 -std=c++20 -Iinclude tests/property_tests.cpp -o property_tests
./property_tests
```

The test checks that CMS and CU never underestimate a key, that CU never exceeds CMS for the same seed, and that the CountSketch error stays bounded. The reference run passes.

## Key results

- CMS framing with a targeted attack costs 1.58 percent of a two-million-packet window.
- Uniform spray has no framing effect at 10 percent.
- Keyed hashing and exact verification reduce framing and ghost eviction to zero.
- Conservative update blocks stealth aliasing but not loud aliasing.
- Four times the memory delays framing to 3.33 percent.
- HeavyKeeper falls to a fingerprint-aware attack at 0.5 percent with 71 million hash evaluations.
- Spoofing the victim's own address defeats every defense at 0.5 percent, including exact counting.

## License

MIT. See LICENSE.
