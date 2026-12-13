import csv
import ipaddress
import sys
from collections import Counter

import pyarrow as pa
import pyarrow.compute as pc
import pyarrow.parquet as pq


def ip_to_u32(s):
    return int(ipaddress.IPv4Address(s))


def write_counts(path, counter):
    with open(path, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["key", "count"])
        for k, v in sorted(counter.items()):
            w.writerow([k, v])


def prepare_cic(src, dst_all, dst_benign):
    t = pq.read_table(
        src,
        columns=["attack_label", "Timestamp", "source_ip", "Total Fwd Packets"],
    )
    ts = t["Timestamp"].to_pylist()
    mask = [s.startswith("7/7/2017") for s in ts]
    t = t.filter(pa.array(mask))
    labels = t["attack_label"].to_pylist()
    ips = t["source_ip"].to_pylist()
    pkts = t["Total Fwd Packets"].to_pylist()
    all_c = Counter()
    benign_c = Counter()
    for lab, ip, n in zip(labels, ips, pkts):
        if ip is None or n is None or n <= 0:
            continue
        key = ip_to_u32(ip)
        all_c[key] += int(n)
        if lab == "BENIGN":
            benign_c[key] += int(n)
    write_counts(dst_all, all_c)
    write_counts(dst_benign, benign_c)
    print("cic all", len(all_c), sum(all_c.values()))
    print("cic benign", len(benign_c), sum(benign_c.values()))


def prepare_mawi(src, dst):
    c = Counter()
    with open(src) as f:
        for line in f:
            p = line.split()
            if len(p) != 2:
                continue
            try:
                c[ip_to_u32(p[0])] += int(p[1])
            except ValueError:
                continue
    write_counts(dst, c)
    print("mawi", len(c), sum(c.values()))


if __name__ == "__main__":
    mode = sys.argv[1]
    if mode == "cic":
        prepare_cic(
            "data/CICIDS_Flow.parquet",
            "data/cic_friday_all.csv",
            "data/cic_friday_benign.csv",
        )
    elif mode == "mawi":
        prepare_mawi("data/mawi_counts.txt", "data/mawi.csv")
