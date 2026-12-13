# Framing the Innocent

Repository: https://github.com/Abdihamitov/The-Cost-of-a-False-Heavy-Hitter

Clone: `git clone https://github.com/Abdihamitov/The-Cost-of-a-False-Heavy-Hitter.git`

A Budget-Resolved Benchmark of Sketch Poisoning in DDoS Detection

Research work by Abdikhamitov Adel
Professional Lyceum of Information Technologies No. 99 under the President of the Kyrgyz Republic

Scientific supervisor: Rustamova Dinara Kosheevna
Candidate of Physical and Mathematical Sciences, Associate Professor
Kyrgyz National University named after J. Balasagyn

December 2026

## Files

- `paper/Framing_the_Innocent.pdf`: submission-ready paper, 20 pages, A4.
- `paper/Framing_the_Innocent.docx`: editable manuscript.
- `paper/paper.md`, `paper/build.py`: source text and document builder.
- `paper/figures_framing/`: the five figures used in the paper.
- `artifact/`: C++20 benchmark, raw results, analysis scripts, and property tests.

## Summary

Sketch data structures are a standard building block of high-speed DDoS detection. Their accuracy guarantees assume that the stream is independent of the hash functions, but an attacker who controls spoofed source addresses can choose the keys that index the counters. This paper isolates that injection channel, proves that insertion-only Count-Min Sketch and conservative update cannot underestimate a key, and derives the packet cost of framing an innocent key above a detection threshold.

The benchmark covers nine defenses, four attack families, nine injection budgets, and sixteen seeds on a two-million-packet Zipf workload. It measures detection quality, memory, and update throughput, and it reports the precomputation cost of each attack.

## Key findings

- Targeted framing costs 1.58 percent of the window. Uniform spray has no framing effect at 10 percent.
- Per-window keyed hashing and exact verification remove collision framing and ghost eviction.
- Conservative update blocks stealth aliasing but not loud aliasing.
- Four times the memory delays framing to 3.33 percent, a factor of 2.1.
- HeavyKeeper resists random collisions but falls to a fingerprint-aware search at 0.5 percent with 71 million hash evaluations.
- Spoofing the victim's own address defeats every defense at 0.5 percent, including exact counting. This case requires source address validation, not a better sketch.

## Reproduction

```
cd artifact
g++ -O3 -march=native -std=c++20 -Iinclude src/bench.cpp -o bench
bash scripts/run_grid.sh
python3 python/analyze.py
python3 python/plots.py
```

The paper is rebuilt with:

```
cd paper
python3 build.py
soffice --headless --convert-to pdf --outdir . Framing_the_Innocent.docx
```

The artifact includes the exact CSV used for every table and figure. The full grid takes about six minutes on a six-core machine; the alias precomputation takes about three minutes.

## License

The code is released under the MIT license in `artifact/LICENSE`. The paper and figures are provided for research and portfolio use.
