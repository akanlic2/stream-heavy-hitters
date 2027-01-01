# E8: Recall@K za razlicite K (M = 4K)
import subprocess
from pathlib import Path

import matplotlib.pyplot as plt
import pandas as pd

KS = (5, 10, 20, 50)
SKEWS = ("1", "0.5")
SEEDS = range(1, 11)


def run(*command):
    subprocess.run([str(part) for part in command], check=True, stdout=subprocess.DEVNULL)


# 1) preuzmi i prevedi projekat
if not Path("stream-heavy-hitters").exists():
    run("git", "clone", "--depth", "1", "https://github.com/akanlic2/stream-heavy-hitters.git")
run("cmake", "-S", "stream-heavy-hitters", "-B", "build",
    "-DCMAKE_BUILD_TYPE=Release", "-DBUILD_TESTING=OFF")
run("cmake", "--build", "build", "-j")

# 2) isti tokovi kao u ostalim eksperimentima (N = 1 000 000, 100 000 kljuceva, seed 1)
for s in SKEWS:
    run(Path("build/stream_hh_generate").resolve(), "--output", f"zipf_s{s}.txt", "--length", 1_000_000,
        "--keys", 100_000, "--skew", s, "--seed", 1)

# 3) mjerenja: 2 toka x 4 vrijednosti K x 10 seedova = 80 pokretanja
csv = Path("e8_k.csv")
csv.unlink(missing_ok=True)
for s in SKEWS:
    for k in KS:
        for seed in SEEDS:
            run(Path("build/stream_hh_eval").resolve(), "--mode", "accuracy", "--input", f"zipf_s{s}.txt",
                "--output", csv, "--k", k, "--m", 4 * k, "--seed", seed)
        print(f"gotovo: s = {s}, K = {k}")

e8 = pd.read_csv(csv)
assert len(e8) == len(SKEWS) * len(KS) * len(SEEDS)

# 4) graf u velicini za izvjestaj
decimal = lambda value, _=None: f"{value:.1f}".replace(".", ",")
with plt.rc_context({"font.size": 8, "axes.titlesize": 8, "lines.linewidth": 1.5,
                     "lines.markersize": 5, "legend.fontsize": 7.5}):
    fig, axes = plt.subplots(1, 2, figsize=(5.45, 2.3), sharey=True, layout="constrained")
    for ax, s, panel in zip(axes, SKEWS, "ab"):
        part = e8[e8["dataset"] == f"zipf_s{s}"]
        stats = part.groupby("k")["recall_at_k"].agg(["mean", "min", "max"])
        oracle = part.groupby("k")["oracle_recall_at_k"].mean()
        x = range(len(KS))
        ax.vlines(x, stats["min"], stats["max"], color="#257de0", linewidth=1, alpha=0.6)
        ax.plot(x, stats["mean"], color="#257de0", marker="o", label="CMS + heap")
        ax.plot(x, oracle, color="#f47230", marker="s", markersize=3.5, linestyle="--",
                label="oracle")
        ax.set_xticks(x, KS)
        ax.set_xlabel("$K$")
        ax.set_title(f"({panel}) $s$ = {s.replace('.', ',')}", loc="left")
        ax.set_ylim(-0.04, 1.06)
        ax.yaxis.set_major_formatter(decimal)
    axes[0].set_ylabel("Recall@$K$")
    axes[0].legend(loc="lower left")
    Path("grafikoni").mkdir(exist_ok=True)
    fig.savefig("grafikoni/e8_k.png", dpi=300)
    plt.show()

print(e8.groupby(["dataset", "k"])[["recall_at_k", "oracle_recall_at_k"]]
        .agg(["mean", "min", "max"]).round(3).to_string())
