import csv
import os

HEADER = [
    "dataset",
    "param",
    "seed",
    "sketch",
    "attack",
    "rho",
    "w",
    "d",
    "phi",
    "k",
    "victims",
    "decoys",
    "space_bits",
    "mode",
]


def add(rows, dataset, param, seed, sketch, attack, rho, w, d, phi, k, victims, decoys, space_bits, mode):
    rows.append(
        [
            dataset,
            param,
            seed,
            sketch,
            attack,
            rho,
            w,
            d,
            phi,
            k,
            victims,
            decoys,
            space_bits,
            mode,
        ]
    )


def main():
    rows = []
    datasets = [
        ("zipf", "1.0"),
        ("mawi", "all"),
        ("cic", "friday"),
    ]
    seeds = list(range(10))
    rhos = [0.0, 0.001, 0.0025, 0.005, 0.01, 0.02, 0.05, 0.10, 0.20]

    for ds, param in datasets:
        for seed in seeds:
            for sketch in ["cms", "cms_cu", "cms_keyed", "cms_verify", "count_sketch"]:
                for attack in ["none", "spray", "loud", "victim"]:
                    for rho in rhos:
                        add(rows, ds, param, seed, sketch, attack, rho, 65536, 4, 0.001, 100, 20, 0, 32, "threshold")

    for ds, param in datasets:
        for seed in seeds:
            for sketch in ["cms_w2", "heavykeeper"]:
                for attack in ["none", "spray", "loud", "victim"]:
                    for rho in rhos:
                        add(rows, ds, param, seed, sketch, attack, rho, 65536, 4, 0.001, 100, 20, 0, 32, "threshold")

    for ds, param in [("zipf", "1.0"), ("mawi", "all")]:
        for seed in range(5):
            for sketch in ["cms", "cms_keyed", "cms_verify", "count_sketch"]:
                for rho in [0.0025, 0.005, 0.01, 0.02, 0.05]:
                    add(rows, ds, param, seed, sketch, "stealth", rho, 16384, 4, 0.001, 100, 5, 0, 32, "threshold")
                for rho in [0.01, 0.02]:
                    add(rows, ds, param, seed, sketch, "loud", rho, 16384, 4, 0.001, 100, 5, 0, 32, "threshold")

    memory_sets = [
        ("cms", 16384, 3),
        ("cms", 65536, 4),
        ("cms", 262144, 5),
        ("cms_w2", 32768, 4),
        ("cms_d8", 65536, 8),
    ]
    for ds, param in [("zipf", "1.0"), ("mawi", "all")]:
        for seed in range(5):
            for sketch, w, d in memory_sets:
                for attack in ["none", "loud"]:
                    for rho in [0.005, 0.01, 0.02]:
                        add(rows, ds, param, seed, sketch, attack, rho, w, d, 0.001, 100, 20, 0, 32, "threshold")

    for ds, param in [("zipf", "1.0"), ("mawi", "all")]:
        for seed in range(5):
            for sketch in ["cms", "cms_keyed", "count_sketch"]:
                for k in [100, 1000]:
                    add(rows, ds, param, seed, sketch, "none", 0.0, 65536, 4, 0.001, k, 0, 0, 32, "topk")
                    for decoys in [1, 5, 10, 25]:
                        add(rows, ds, param, seed, sketch, "evict", 0.0, 65536, 4, 0.001, k, 0, decoys, 32, "topk")

    for seed in range(10):
        for sketch in ["cms", "count_sketch"]:
            for rho in [0.005, 0.01, 0.02, 0.05, 0.10]:
                add(rows, "zipf", "1.0", seed, sketch, "neg", rho, 65536, 4, 0.001, 100, 20, 0, 32, "threshold")

    for seed in range(10):
        for sketch in ["cms", "heavykeeper"]:
            for e in [10, 50, 100, 500, 1000]:
                add(rows, "zipf", "1.0", seed, sketch, "decay", 1.0, 16384, 4, 0.0001, 100, 20, e, 32, "threshold")

    rows.sort(key=lambda r: (r[0], r[1], int(r[2]), r[3], r[4], float(r[5]), int(r[6]), int(r[7])))

    os.makedirs("grids", exist_ok=True)
    with open("grids/grid_all.csv", "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(HEADER)
        w.writerows(rows)

    for seed in range(10):
        subset = [r for r in rows if int(r[2]) == seed]
        with open(f"grids/grid_seed{seed}.csv", "w", newline="") as f:
            w = csv.writer(f, lineterminator="\n")
            w.writerow(HEADER)
            w.writerows(subset)

    print("rows", len(rows))


if __name__ == "__main__":
    main()
