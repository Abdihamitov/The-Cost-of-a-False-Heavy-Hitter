# The Cost of a False Heavy Hitter

Repository: https://github.com/Abdihamitov/The-Cost-of-a-False-Heavy-Hitter

Clone: `git clone https://github.com/Abdihamitov/The-Cost-of-a-False-Heavy-Hitter.git`

Targeted framing attacks on sketch-based DDoS detection, with a reproducible benchmark of attack budgets, detection quality, and defense costs.

The paper is in [paper/paper.pdf](paper/paper.pdf). The source is [paper/paper.html](paper/paper.html), rendered with WeasyPrint.

## What is in this repository

- `benchmark/src/` contains the C++20 implementations of Count-Min, CM-CU, CountSketch, HeavyKeeper, the framing and eviction attacks, and the collision finder.
- `benchmark/src/deflate.cpp` contains the CountSketch and HeavyKeeper deflation microbenchmark.
- `benchmark/src/throughput.cpp` contains the single-core throughput benchmark.
- `benchmark/scripts/make_grid.py` generates the 8,640-run grid.
- `benchmark/scripts/prepare_data.py` converts the MAWI and CIC-IDS2017 traces to the benchmark format.
- `benchmark/scripts/analyze.py` and `benchmark/scripts/plot_deflation.py` produce the figures and the summary tables.
- `benchmark/grids/` contains the exact grid used in the paper.
- `paper/` contains the paper source, the CSS, and the figures.

## Build

```sh
cd benchmark
g++ -O3 -march=native -std=c++20 -o bench src/bench.cpp
g++ -O3 -march=native -std=c++20 -o deflate src/deflate.cpp
g++ -O3 -march=native -std=c++20 -o throughput src/throughput.cpp
```

The code has no external dependencies beyond a C++20 compiler.

## Data

The synthetic Zipf stream is generated inside the benchmark. The real traces are public:

- MAWI samplepoint-F, 1 June 2025, 14:00, `https://mawi.wide.ad.jp/mawi/samplepoint-F/2025/`
- CIC-IDS2017, Friday 7 July 2017, `https://www.unb.ca/cic/datasets/ids-2017.html`

Download the MAWI trace, keep the first three million packets, count source IPv4 addresses, and run `python3 scripts/prepare_data.py mawi`. For CIC, download the flow parquet used in the paper and run `python3 scripts/prepare_data.py cic`. The scripts expect `data/mawi_counts.txt` and `data/CICIDS_Flow.parquet`.

## Reproduce the paper

```sh
cd benchmark
python3 scripts/make_grid.py
for s in 0 1 2 3 4 5 6 7 8 9; do
  ./bench grids/grid_seed$s.csv results/seed$s.csv
done
./bench grids/grid_cu.csv results/cu.csv
./bench grids/grid_hk.csv results/hk.csv
./deflate 1000000 > results/deflate.csv
./throughput 10000000 > results/throughput.csv
python3 scripts/analyze.py
python3 scripts/plot_deflation.py
cd ../paper
python3 -c "from weasyprint import HTML; HTML('paper.html').write_pdf('paper.pdf')"
```

The per-seed runs can go in parallel; each takes about five minutes on one core. The paper reports the means over ten seeds; the 95% bootstrap intervals are computed in `analyze.py`. `grid_cu.csv` and `grid_hk.csv` are the CU-aware and corrected-HeavyKeeper subsets used in the final paper.

## Authors

- Abdikhamitov Adel, Professional Lyceum of Information Technologies No. 99 under the President of the Kyrgyz Republic
- Rustamova Dinara Kosheevna, Kyrgyz National University named after J. Balasagyn

## License

The code is released for defensive research. The paper and figures are licensed under CC BY 4.0. The traces keep their original licenses.
