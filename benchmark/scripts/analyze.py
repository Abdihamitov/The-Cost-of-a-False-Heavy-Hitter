import glob
import json
import os

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

plt.rcParams.update(
    {
        "font.family": "DejaVu Serif",
        "font.size": 8,
        "axes.titlesize": 8,
        "axes.labelsize": 8,
        "xtick.labelsize": 7,
        "ytick.labelsize": 7,
        "legend.fontsize": 6.5,
        "lines.linewidth": 1.1,
        "lines.markersize": 3.2,
        "figure.dpi": 300,
        "savefig.dpi": 300,
        "savefig.bbox": "tight",
        "axes.grid": True,
        "grid.alpha": 0.25,
        "grid.linewidth": 0.4,
    }
)

FIG = "../paper/figures"


def load_results():
    frames = []
    for path in sorted(glob.glob("results/seed*.csv")):
        df = pd.read_csv(path)
        frames.append(df)
    df = pd.concat(frames, ignore_index=True)
    df = df.dropna(subset=["mode"])
    if os.path.exists("results/cu.csv"):
        cu = pd.read_csv("results/cu.csv")
        df = df[~((df["sketch"] == "cms_cu") & (df["attack"] == "loud"))]
        df = pd.concat([df, cu], ignore_index=True)
    if os.path.exists("results/hk.csv"):
        hk = pd.read_csv("results/hk.csv")
        df = df[df["sketch"] != "heavykeeper"]
        df = pd.concat([df, hk], ignore_index=True)
    df = df[~df["attack"].isin(["neg", "decay"])]
    df["budget_pct"] = df["rho"] * 100.0
    df["T"] = df["phi"] * df["total_weight"]
    df["under_rate"] = np.where(
        df["victims_selected"] > 0,
        df["victim_below"] / df["victims_selected"],
        np.nan,
    )
    df["est_ratio"] = np.where(df["T"] > 0, df["mean_victim_estimate"] / df["T"], np.nan)
    return df


def ci95(values):
    values = np.asarray(values, dtype=float)
    values = values[np.isfinite(values)]
    if len(values) == 0:
        return np.nan, np.nan, np.nan
    mean = values.mean()
    if len(values) == 1:
        return mean, mean, mean
    boot = np.random.default_rng(7).choice(values, size=(2000, len(values)), replace=True)
    means = boot.mean(axis=1)
    return mean, np.percentile(means, 2.5), np.percentile(means, 97.5)


def aggregate(df, keys, value):
    rows = []
    for name, g in df.groupby(keys, dropna=False):
        mean, lo, hi = ci95(g[value])
        row = dict(zip(keys, name if isinstance(name, tuple) else (name,)))
        row["mean"] = mean
        row["lo"] = lo
        row["hi"] = hi
        row["n"] = len(g)
        rows.append(row)
    return pd.DataFrame(rows)


def plot_framing(df):
    datasets = [("zipf", "1.0", "Synthetic Zipf"), ("mawi", "all", "MAWI"), ("cic", "friday", "CIC-IDS2017")]
    sketches = [
        ("cms", "CMS", "C0", "o", "-"),
        ("cms_cu", "CM-CU", "C1", "s", "-"),
        ("count_sketch", "CountSketch", "C2", "^", "-"),
        ("heavykeeper", "HeavyKeeper", "C5", "P", "--"),
        ("cms_keyed", "Keyed CMS", "C3", "D", "-"),
        ("cms_verify", "CMS + verify", "C4", "v", "-"),
    ]
    fig, axes = plt.subplots(1, 3, figsize=(7.2, 2.75), sharey=True)
    handles = []
    labels = []
    for ax, (ds, param, title) in zip(axes, datasets):
        sub = df[
            (df["dataset"] == ds)
            & (df["param"] == param)
            & (df["attack"] == "loud")
            & (df["mode"] == "threshold")
            & (df["w"] == 65536)
            & (df["d"] == 4)
            & (df["victims"] == 20)
        ]
        for sketch, label, color, marker, ls in sketches:
            s = sub[sub["sketch"] == sketch]
            if s.empty:
                continue
            agg = aggregate(s, ["budget_pct"], "fsr")
            h, = ax.plot(agg["budget_pct"], agg["mean"], color=color, marker=marker, ls=ls, label=label)
            if ds == "zipf":
                handles.append(h)
                labels.append(label)
        ax.set_title(title)
        ax.set_xlabel("Injected packets (% of window)")
        ax.set_xlim(-0.4, 20.4)
        ax.set_ylim(-0.02, 1.04)
    axes[0].set_ylabel("Framing success rate")
    fig.legend(handles, labels, loc="lower center", ncol=3, frameon=False, bbox_to_anchor=(0.5, -0.03))
    plt.subplots_adjust(bottom=0.34)
    fig.savefig(os.path.join(FIG, "fig_framing.png"))
    plt.close(fig)


def plot_attack_classes(df):
    ds, param = "zipf", "1.0"
    sub = df[
        (df["dataset"] == ds)
        & (df["param"] == param)
        & (df["sketch"] == "cms")
        & (df["mode"] == "threshold")
        & (df["w"] == 65536)
        & (df["d"] == 4)
        & (df["victims"] == 20)
    ]
    attacks = [
        ("spray", "Spray", "C0", "o", "--"),
        ("loud", "Loud framing", "C1", "s", "-"),
        ("victim", "Victim-source spoofing", "C3", "D", "-"),
    ]
    fig, ax = plt.subplots(figsize=(3.4, 2.5))
    for attack, label, color, marker, ls in attacks:
        s = sub[sub["attack"] == attack]
        agg = aggregate(s, ["budget_pct"], "fsr")
        ax.plot(agg["budget_pct"], agg["mean"], color=color, marker=marker, ls=ls, label=label)
    ax.set_xlabel("Injected packets (% of window)")
    ax.set_ylabel("Victims reported")
    ax.set_xlim(-0.4, 20.4)
    ax.set_ylim(-0.02, 1.04)
    ax.legend(loc="lower right", frameon=False)
    fig.savefig(os.path.join(FIG, "fig_attack_classes.png"))
    plt.close(fig)


def plot_memory(df):
    sub = df[
        (df["dataset"] == "zipf")
        & (df["param"] == "1.0")
        & (df["attack"] == "loud")
        & (df["mode"] == "threshold")
        & (df["victims"] == 20)
    ]
    sub = sub[np.isclose(sub["rho"], 0.01)]
    labels = {
        ("cms", 16384, 3): "CMS 2^14 x 3",
        ("cms", 65536, 4): "CMS 2^16 x 4",
        ("cms", 262144, 5): "CMS 2^18 x 5",
        ("cms_w2", 32768, 4): "CMS 2^17 x 4",
        ("cms_d8", 65536, 8): "CMS 2^16 x 8",
    }
    fig, ax = plt.subplots(figsize=(3.4, 2.5))
    for (sketch, w, d), label in labels.items():
        s = sub[(sub["sketch"] == sketch) & (sub["w"] == w) & (sub["d"] == d)]
        if s.empty:
            continue
        agg = aggregate(s, ["seed"], "fsr")
        mem = s["memory_bytes"].mean() / (1024.0 * 1024.0)
        ax.scatter(mem, agg["mean"].iloc[0], s=22, label=label)
    ax.set_xlabel("Sketch memory (MiB)")
    ax.set_ylabel("Framing success rate at 1%")
    ax.set_ylim(-0.02, 1.04)
    ax.legend(loc="upper left", frameon=False)
    fig.savefig(os.path.join(FIG, "fig_memory.png"))
    plt.close(fig)


def plot_eviction(df):
    fig, axes = plt.subplots(1, 2, figsize=(7.2, 2.5), sharey=True)
    for ax, k in zip(axes, [100, 1000]):
        sub = df[(df["dataset"] == "zipf") & (df["param"] == "1.0") & (df["mode"] == "topk") & (df["k"] == k)]
        for sketch, label, color, marker in [
            ("cms", "CMS", "C0", "o"),
            ("cms_keyed", "Keyed CMS", "C3", "D"),
            ("count_sketch", "CountSketch", "C2", "^"),
        ]:
            base = sub[(sub["sketch"] == sketch) & (sub["attack"] == "none")]
            if not base.empty:
                b = base["eviction_rate"].mean()
                ax.axhline(b, color=color, ls=":", lw=0.8)
            s = sub[(sub["sketch"] == sketch) & (sub["attack"] == "evict")]
            agg = aggregate(s, ["decoys"], "eviction_rate")
            ax.plot(agg["decoys"], agg["mean"], color=color, marker=marker, label=label)
        ax.set_title("k = %d" % k)
        ax.set_xlabel("Decoys")
        ax.set_xlim(0, 26)
        ax.set_ylim(-0.02, 1.04)
    axes[0].set_ylabel("Eviction rate")
    axes[0].legend(loc="upper left", frameon=False)
    fig.savefig(os.path.join(FIG, "fig_eviction.png"))
    plt.close(fig)


def plot_neg(df):
    d = pd.read_csv("results/deflate.csv")
    cs = d[d["sketch"] == "count_sketch"]
    cms = d[d["sketch"] == "cms_control"]
    fig, ax = plt.subplots(figsize=(3.4, 2.5))
    ax.scatter(cs["true_count"], cs["ratio"], color="C2", marker="^", label="CountSketch")
    ax.scatter(cms["true_count"], cms["ratio"], color="C0", marker="o", label="CMS control")
    ax.axhline(1.0, color="#777", ls="--", lw=0.8)
    ax.axhline(0.9, color="#777", ls=":", lw=0.8)
    ax.set_xlabel("True count of target")
    ax.set_ylabel("Post-attack estimate / baseline")
    ax.set_ylim(-0.02, 1.2)
    ax.legend(loc="upper right", frameon=False)
    fig.savefig(os.path.join(FIG, "fig_countsketch.png"))
    plt.close(fig)


def plot_decay(df):
    d = pd.read_csv("results/deflate.csv")
    hk = d[d["sketch"] == "heavykeeper"].copy()

    def group(c):
        if c <= 30:
            return "20"
        if c <= 70:
            return "50"
        if c <= 150:
            return "100"
        return "200"

    hk["group"] = hk["true_count"].apply(group)
    fig, ax = plt.subplots(figsize=(3.4, 2.5))
    for g, color, marker in [("20", "C0", "o"), ("50", "C1", "s"), ("100", "C2", "^"), ("200", "C3", "D")]:
        s = hk[hk["group"] == g]
        agg = s.groupby("E")["ratio"].mean()
        ax.plot(agg.index, agg.values, marker=marker, color=color, label="c = %s" % g)
    ax.axhline(1.0, color="#777", ls="--", lw=0.8)
    ax.set_xscale("log")
    ax.set_xlabel("Decay packets per target")
    ax.set_ylabel("Post-attack estimate / baseline")
    ax.set_ylim(-0.02, 1.15)
    ax.legend(loc="lower left", frameon=False)
    fig.savefig(os.path.join(FIG, "fig_heavykeeper.png"))
    plt.close(fig)


def plot_throughput():
    path = "results/throughput.csv"
    if not os.path.exists(path):
        return
    df = pd.read_csv(path)
    df = df[(df["w"] == 65536) & (df["d"] == 4)]
    order = ["cms", "cms_cu", "count_sketch", "heavykeeper"]
    labels = {"cms": "CMS", "cms_cu": "CM-CU", "count_sketch": "CountSketch", "heavykeeper": "HeavyKeeper"}
    df["sketch"] = pd.Categorical(df["sketch"], categories=order, ordered=True)
    df = df.sort_values("sketch")
    fig, ax = plt.subplots(figsize=(3.4, 2.2))
    ax.bar([labels[x] for x in df["sketch"]], df["mpps"], color=["C0", "C1", "C2", "C5"])
    ax.set_ylabel("Mpps, single core")
    ax.set_ylim(0, df["mpps"].max() * 1.25)
    for i, v in enumerate(df["mpps"]):
        ax.text(i, v * 1.03, "%.1f" % v, ha="center", va="bottom", fontsize=7)
    ax.tick_params(axis="x", rotation=15)
    fig.savefig(os.path.join(FIG, "fig_throughput.png"))
    plt.close(fig)


def main():
    os.makedirs(FIG, exist_ok=True)
    df = load_results()
    df.to_csv("results/all.csv", index=False)
    plot_framing(df)
    plot_attack_classes(df)
    plot_memory(df)
    plot_eviction(df)
    plot_neg(df)
    plot_decay(df)
    plot_throughput()
    summary = aggregate(
        df,
        ["dataset", "param", "sketch", "attack", "rho", "w", "d", "phi", "k", "mode"],
        "fsr",
    )
    summary.to_csv("results/summary_fsr.csv", index=False)
    print(df.shape)
    print(summary.head())


if __name__ == "__main__":
    main()
