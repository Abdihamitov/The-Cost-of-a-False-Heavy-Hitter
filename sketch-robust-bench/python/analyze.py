import numpy as np
import pandas as pd
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RUNS = ROOT / "results" / "runs.csv"
OUT = ROOT / "results"
rng = np.random.default_rng(2026)

df = pd.read_csv(RUNS)
df["rho"] = df["rho"].astype(float)
metrics = ["fsr", "fsr_quiet", "fsr_border", "precision_thr", "recall_thr", "f1_thr",
           "precision_topk", "recall_topk", "f1_topk", "evict", "fpr_probe", "mean_over",
           "alias_vis", "flags", "true_hh"]


def ci95(x):
    x = np.asarray(x, dtype=float)
    if len(x) < 2:
        return float(x.mean()), float(x.mean()), float(x.mean())
    bs = rng.choice(x, size=(4000, len(x)), replace=True).mean(axis=1)
    return float(x.mean()), float(np.percentile(bs, 2.5)), float(np.percentile(bs, 97.5))


rows = []
for (defense, attack, rho), g in df.groupby(["defense", "attack", "rho"]):
    for m in metrics:
        mean, lo, hi = ci95(g[m])
        rows.append({"defense": defense, "attack": attack, "rho": rho, "metric": m,
                     "mean": mean, "lo": lo, "hi": hi, "n": len(g)})
summary = pd.DataFrame(rows)
summary.to_csv(OUT / "summary.csv", index=False)

crit_rows = []
for (defense, attack), g in df.groupby(["defense", "attack"]):
    per_seed = []
    for seed, s in g.groupby("seed"):
        s = s.sort_values("rho")
        rhos = s["rho"].values
        fsr = s["fsr"].values
        value = np.nan
        for i in range(len(rhos)):
            if fsr[i] >= 0.5:
                if i == 0:
                    value = rhos[i]
                else:
                    x0, x1 = rhos[i - 1], rhos[i]
                    y0, y1 = fsr[i - 1], fsr[i]
                    value = x0 + (0.5 - y0) * (x1 - x0) / (y1 - y0)
                break
        per_seed.append(value if not np.isnan(value) else 0.10)
    arr = np.array(per_seed)
    mean, lo, hi = ci95(arr)
    censored = int(np.sum(arr >= 0.10))
    crit_rows.append({"defense": defense, "attack": attack, "rho_star": mean,
                      "lo": lo, "hi": hi, "censored": censored})
crit = pd.DataFrame(crit_rows)
crit.to_csv(OUT / "critical.csv", index=False)

base = df[df["rho"] == 0].groupby("defense").agg(
    precision=("precision_thr", "mean"), recall=("recall_thr", "mean"),
    topk_precision=("precision_topk", "mean"), topk_recall=("recall_topk", "mean"),
    flags=("flags", "mean"), mem=("mem_bytes", "mean"), sec=("seconds", "mean"))
tp = pd.read_csv(ROOT / "results" / "throughput.csv").set_index("defense")
base = base.join(tp, how="left")
base.to_csv(OUT / "table_baseline.csv")

t2 = df[(df["attack"] == "A2_stealth") & np.isclose(df["rho"], 0.02)].groupby("defense").agg(
    fsr=("fsr", "mean"), evict=("evict", "mean"), precision=("precision_thr", "mean"),
    recall=("recall_thr", "mean"), vis=("alias_vis", "mean"), flags=("flags", "mean"))
t2.to_csv(OUT / "table_a2_2pct.csv")

t3 = df[(df["attack"] == "A1_loud") & np.isclose(df["rho"], 0.02)].groupby("defense").agg(
    fsr=("fsr", "mean"), evict=("evict", "mean"), precision=("precision_thr", "mean"),
    vis=("alias_vis", "mean"), flags=("flags", "mean"))
t3.to_csv(OUT / "table_a1_2pct.csv")

t4 = df[(df["attack"] == "A2_stealth") & np.isclose(df["rho"], 0.05)].groupby("defense").agg(
    evict=("evict", "mean"), precision_topk=("precision_topk", "mean"),
    recall_topk=("recall_topk", "mean"), vis=("alias_vis", "mean"))
t4.to_csv(OUT / "table_evict_5pct.csv")

t5 = df[(df["attack"] == "A3_source_spoof") & np.isclose(df["rho"], 0.005)].groupby("defense").agg(
    fsr=("fsr", "mean"), precision=("precision_thr", "mean"))
t5.to_csv(OUT / "table_a3_halfpct.csv")

pairs = [("A2_stealth", "cms", "cms_verify", 0.05, "evict"),
         ("A2_stealth", "cms", "cms_cu", 0.05, "evict"),
         ("A2_stealth", "cms", "cms_keyed", 0.05, "evict"),
         ("A2_stealth", "cms", "cms_8x", 0.05, "evict"),
         ("A1_loud", "cms", "cms_verify", 0.05, "evict"),
         ("A1_loud", "cms", "cms_keyed", 0.05, "fsr")]
prow = []
for attack, a, b, rho, metric in pairs:
    sa = df[(df.defense == a) & (df.attack == attack) & np.isclose(df.rho, rho)].sort_values("seed")
    sb = df[(df.defense == b) & (df.attack == attack) & np.isclose(df.rho, rho)].sort_values("seed")
    d = sa[metric].values - sb[metric].values
    mean, lo, hi = ci95(d)
    p = float(np.mean(rng.choice(d, size=(8000, len(d)), replace=True).mean(axis=1) <= 0.0))
    prow.append({"attack": attack, "a": a, "b": b, "rho": rho, "metric": metric,
                 "diff": mean, "lo": lo, "hi": hi, "p_boot": p})
pd.DataFrame(prow).to_csv(OUT / "paired.csv", index=False)

print(crit.pivot(index="defense", columns="attack", values="rho_star").round(4))
print("\nbaseline")
print(base.round(3))
print("\nA2 at 2%")
print(t2.round(3))
print("\nA1 at 2%")
print(t3.round(3))
print("\nEviction at 5% A2")
print(t4.round(3))
print("\nA3 at 0.5%")
print(t5.round(3))
print("\npaired")
print(pd.read_csv(OUT / "paired.csv").round(4))
