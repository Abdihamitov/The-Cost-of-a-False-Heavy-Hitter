import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "paper" / "figures"
OUT.mkdir(parents=True, exist_ok=True)
S = pd.read_csv(ROOT / "results" / "summary.csv")
df = pd.read_csv(ROOT / "results" / "runs.csv")
df["rho"] = df["rho"].astype(float)

plt.rcParams.update({
    "font.family": "serif",
    "font.serif": ["DejaVu Serif"],
    "font.size": 9,
    "axes.labelsize": 9,
    "axes.titlesize": 9,
    "legend.fontsize": 7.5,
    "xtick.labelsize": 8,
    "ytick.labelsize": 8,
    "axes.spines.top": False,
    "axes.spines.right": False,
    "axes.grid": True,
    "grid.alpha": 0.25,
    "grid.linewidth": 0.5,
    "lines.linewidth": 1.5,
    "lines.markersize": 4,
    "figure.dpi": 300,
    "savefig.bbox": "tight",
})

C = {
    "cms": "#0072B2",
    "cms_cu": "#009E73",
    "count_sketch": "#E69F00",
    "heavykeeper": "#CC79A7",
    "cms_keyed": "#56B4E9",
    "cms_verify": "#D55E00",
    "cms_8x": "#7F7F7F",
    "exact": "#000000",
}
LAB = {
    "cms": "CMS",
    "cms_cu": "CMS-CU",
    "count_sketch": "CountSketch",
    "heavykeeper": "HeavyKeeper",
    "cms_keyed": "CMS keyed",
    "cms_verify": "CMS verify",
    "cms_8x": "CMS 8x memory",
    "exact": "Exact",
}


def series(defense, attack, metric):
    x = S[(S.defense == defense) & (S.attack == attack) & (S.metric == metric)].sort_values("rho")
    return x["rho"].values * 100.0, x["mean"].values, x["lo"].values, x["hi"].values


def fig1():
    fig, ax = plt.subplots(figsize=(6.6, 3.1))
    spec = [("A0_spray", "A0 spray", "#000000", "--", "o"),
            ("A3_source_spoof", "A3 source spoofing", C["cms_verify"], "-", "D"),
            ("A2_stealth", "A2 stealth framing", C["count_sketch"], "-", "^"),
            ("A1_loud", "A1 loud framing", C["cms"], "--", "s")]
    for attack, lab, color, ls, mk in spec:
        x, y, lo, hi = series("cms", attack, "fsr")
        ax.plot(x, y, ls, color=color, marker=mk, label=lab,
                markerfacecolor="none" if attack == "A1_loud" else color)
        ax.fill_between(x, lo, hi, color=color, alpha=0.10, linewidth=0)
    ax.set_xlabel("Injected packets (% of window)")
    ax.set_ylabel("Framing success rate")
    ax.set_ylim(-0.03, 1.05)
    ax.set_xlim(0, 10.2)
    ax.legend(loc="center right", frameon=False)
    fig.savefig(OUT / "fig1_framing.png")
    plt.close(fig)


def fig2():
    fig, axes = plt.subplots(1, 2, figsize=(6.8, 3.7), sharey=True)
    left = ["cms", "cms_cu", "count_sketch", "heavykeeper"]
    right = ["cms", "cms_verify", "cms_keyed", "cms_8x", "exact"]
    for ax, group, title in [(axes[0], left, "(a) unprotected estimators"),
                             (axes[1], right, "(b) protected deployments")]:
        for d in group:
            x, y, lo, hi = series(d, "A2_stealth", "fsr")
            ax.plot(x, y, color=C[d], marker="o", label=LAB[d] if not (ax is axes[1] and d == "cms") else None)
            ax.fill_between(x, lo, hi, color=C[d], alpha=0.10, linewidth=0)
        ax.set_title(title)
        ax.set_xlabel("Injected packets (% of window)")
        ax.set_xlim(0, 10.2)
        ax.set_ylim(-0.03, 1.05)
    axes[0].set_ylabel("Framing success rate")
    handles, labels = axes[0].get_legend_handles_labels()
    h2, l2 = axes[1].get_legend_handles_labels()
    fig.legend(handles + h2, labels + l2, loc="lower center", ncol=3, frameon=False,
               bbox_to_anchor=(0.5, -0.02))
    fig.subplots_adjust(bottom=0.28)
    fig.savefig(OUT / "fig2_defenses.png")
    plt.close(fig)


def fig3():
    fig, ax = plt.subplots(figsize=(6.6, 3.7))
    group = ["cms", "count_sketch", "cms_cu", "cms_verify", "cms_keyed", "cms_8x"]
    for d in group:
        x, y, lo, hi = series(d, "A2_stealth", "evict")
        ls = "--" if d in ("cms_verify", "cms_keyed") else "-"
        ax.plot(x, y, ls, color=C[d], marker="o", label=LAB[d])
        ax.fill_between(x, lo, hi, color=C[d], alpha=0.10, linewidth=0)
    ax.set_xlabel("Injected packets (% of window)")
    ax.set_ylabel("Benign top-50 keys evicted")
    ax.set_ylim(-0.01, 0.115)
    ax.set_xlim(0, 10.2)
    ax.legend(loc="lower center", frameon=False, ncol=3, bbox_to_anchor=(0.5, -0.42))
    fig.subplots_adjust(bottom=0.30)
    fig.savefig(OUT / "fig3_eviction.png")
    plt.close(fig)


def fig4():
    crit = pd.read_csv(ROOT / "results" / "critical.csv")
    order = ["cms", "count_sketch", "cms_cu", "cms_8x", "cms_verify", "cms_keyed", "heavykeeper", "exact"]
    a1 = crit[crit.attack == "A1_loud"].set_index("defense")
    a2 = crit[crit.attack == "A2_stealth"].set_index("defense")
    y = np.arange(len(order))
    h = 0.36
    fig, ax = plt.subplots(figsize=(6.4, 3.2))
    for i, d in enumerate(order):
        for j, (tab, lab, color) in enumerate([(a1, "A1 loud", C["cms"]), (a2, "A2 stealth", C["count_sketch"])]):
            val = tab.loc[d, "rho_star"] * 100.0
            cens = bool(tab.loc[d, "censored"] > 0)
            ax.barh(i + (j - 0.5) * h, val, height=h, color=color,
                    hatch="///" if cens else None, edgecolor="white", linewidth=0.4,
                    label=lab if i == 0 else None)
            if not cens:
                ax.text(val + 0.08, i + (j - 0.5) * h, f"{val:.1f}", va="center", fontsize=6.5)
            else:
                ax.text(9.5, i + (j - 0.5) * h, ">10", va="center", ha="right", fontsize=6.2)
    ax.set_yticks(y)
    ax.set_yticklabels([LAB[d] for d in order])
    ax.set_xscale("log")
    ax.set_xlim(0.5, 14)
    ax.set_xlabel("Critical budget for FSR = 0.5 (%, log scale)")
    ax.axvline(10, color="black", linewidth=0.7, linestyle=":")
    ax.legend(loc="lower right", frameon=False)
    ax.grid(axis="y", visible=False)
    fig.savefig(OUT / "fig4_critical.png")
    plt.close(fig)


def fig5():
    fig, ax = plt.subplots(figsize=(6.0, 3.0))
    for attack, lab, color, mk in [("A1_loud", "A1 loud aliases", C["cms"], "s"),
                                   ("A2_stealth", "A2 stealth aliases", C["count_sketch"], "^")]:
        x, y, lo, hi = series("cms", attack, "alias_vis")
        ax.plot(x, y, color=color, marker=mk, label=lab)
        ax.fill_between(x, lo, hi, color=color, alpha=0.12, linewidth=0)
    ax.axhline(2000, color=C["cms_verify"], linestyle="--", linewidth=1)
    ax.text(6.3, 2700, "detection threshold", color=C["cms_verify"], fontsize=7)
    ax.set_yscale("log")
    ax.set_ylim(20, 20000)
    ax.set_xlim(0, 10.2)
    ax.set_xlabel("Injected packets (% of window)")
    ax.set_ylabel("Largest alias estimate")
    ax.legend(loc="lower right", frameon=False)
    fig.savefig(OUT / "fig5_visibility.png")
    plt.close(fig)


fig1()
fig2()
fig3()
fig4()
fig5()
print("figures written")
