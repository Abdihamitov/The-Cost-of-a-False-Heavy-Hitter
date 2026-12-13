import os

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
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

df = pd.read_csv("results/deflate.csv")
cs = df[df["sketch"] == "count_sketch"]
cms = df[df["sketch"] == "cms_control"]
hk = df[df["sketch"] == "heavykeeper"].copy()

def group(c):
    if c <= 30:
        return "20"
    if c <= 70:
        return "50"
    if c <= 150:
        return "100"
    return "200"

hk["group"] = hk["true_count"].apply(group)

fig, axes = plt.subplots(1, 2, figsize=(7.2, 2.5), sharey=True)
ax = axes[0]
ax.scatter(cs["true_count"], cs["ratio"], color="C2", marker="^", label="CountSketch")
ax.scatter(cms["true_count"], cms["ratio"], color="C0", marker="o", label="CMS control")
ax.axhline(1.0, color="#777", ls="--", lw=0.8)
ax.axhline(0.9, color="#777", ls=":", lw=0.8)
ax.set_title("CountSketch deflation")
ax.set_xlabel("True count of target")
ax.set_ylabel("Post-attack estimate / baseline")
ax.set_ylim(-0.02, 1.2)
ax.legend(loc="center right", frameon=True, framealpha=0.92, edgecolor="none")

ax = axes[1]
for g, color, marker in [("20", "C0", "o"), ("50", "C1", "s"), ("100", "C2", "^"), ("200", "C3", "D")]:
    s = hk[hk["group"] == g]
    agg = s.groupby("E")["ratio"].mean()
    ax.plot(agg.index, agg.values, marker=marker, color=color, label="c = %s" % g)
ax.axhline(1.0, color="#777", ls="--", lw=0.8)
ax.set_xscale("log")
ax.set_title("HeavyKeeper decay")
ax.set_xlabel("Decay packets per target")
ax.set_ylim(-0.02, 1.15)
ax.legend(loc="lower left", frameon=False)

fig.savefig("../paper/figures/fig_deflation.png")
plt.close(fig)
print("ok")
