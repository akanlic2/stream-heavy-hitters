"""Grafovi za izvjestaj, u sirini teksta ACM acmsmall stranice.

Pokretanje iz korijena projekta:  python analysis/make_figures.py
Cita results/*.csv i pise IZVJESTAJ/figures/*.png. Opisi slika su u main.tex.
"""
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from matplotlib.ticker import FuncFormatter, NullFormatter, NullLocator

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "IZVJESTAJ" / "figures"
WIDTH = 5.45  # sirina teksta u incima; slika se u LaTeX-u ne skalira

BLUE, ORANGE, MUTED, GRID, AXIS = "#257de0", "#f47230", "#666666", "#e7e7e7", "#c2c2c2"
plt.rcParams.update({
    "font.size": 8, "axes.titlesize": 8, "axes.titlelocation": "left",
    "axes.labelcolor": MUTED, "axes.edgecolor": AXIS,
    "axes.spines.top": False, "axes.spines.right": False,
    "axes.grid": True, "axes.axisbelow": True, "grid.color": GRID, "grid.linewidth": 0.6,
    "xtick.color": MUTED, "ytick.color": MUTED, "legend.fontsize": 7.5,
    "legend.frameon": False, "lines.linewidth": 1.5, "lines.markersize": 5,
    "pdf.fonttype": 42, "savefig.bbox": "tight", "savefig.pad_inches": 0.02,
})


def read(name):
    return pd.read_csv(ROOT / "results" / f"{name}.csv")


def number(value, decimals=0):
    return f"{value:,.{decimals}f}".replace(",", " ").replace(".", ",").replace(" ", ".")


def plain(value, _=None):
    if value == 0 or float(value).is_integer():
        return number(value)
    return number(value, max(1, -int(np.floor(np.log10(abs(value))))))


def summary(frame, by, column):
    return frame.groupby(by)[column].agg(["mean", "min", "max"])


def skew(frame):
    return frame["dataset"].str.extract(r"_s([\d.]+)", expand=False).astype(float)


def plot_range(ax, stats, color=BLUE, label=None, x=None, **style):
    """Prosjek preko 10 seedova; uspravna crta je raspon min-max."""
    x = stats.index if x is None else x
    ax.vlines(x, stats["min"], stats["max"], color=color, linewidth=1, alpha=0.6)
    ax.plot(x, stats["mean"], color=color, label=label, markeredgecolor="white",
            markeredgewidth=0.8, **{"marker": "o", **style})


def log_axis(ax, which, ticks):
    axis = ax.xaxis if which == "x" else ax.yaxis
    ax.set(**{f"{which}scale": "log"})
    axis.set_ticks(ticks)
    axis.set_minor_locator(NullLocator())
    axis.set_major_formatter(FuncFormatter(plain))
    axis.set_minor_formatter(NullFormatter())


def recall_axis(ax, label=True):
    ax.set_ylim(-0.04, 1.06)
    ax.set_yticks(np.arange(0, 1.01, 0.2))
    ax.yaxis.set_major_formatter(FuncFormatter(lambda v, _: number(v, 1)))
    if label:
        ax.set_ylabel("Recall@10")


def legend_below(fig, ax, columns):
    handles, labels = ax.get_legend_handles_labels()
    fig.legend(handles, labels, loc="upper center", bbox_to_anchor=(0.5, 0.01), ncol=columns)


def save(fig, name):
    fig.savefig(OUT / f"{name}.png", dpi=300)
    plt.close(fig)


def e1a():
    data = read("e1a_width")
    error = summary(data, "width", "mean_absolute_error")
    widths = error.index.to_numpy()
    fig, ax = plt.subplots(figsize=(WIDTH * 0.8, 2.4), layout="constrained")
    ax.plot(widths, data["n_total"].iloc[0] / widths, color=MUTED, linestyle="--",
            label="granica $N/w$")
    plot_range(ax, error, label="izmjereno, prosjek i raspon")
    log_axis(ax, "x", widths)
    log_axis(ax, "y", [50, 100, 200, 500, 1000, 2000, 5000])
    ax.set_ylim(40, 5500)
    ax.set_xlabel("širina $w$ (log)")
    ax.set_ylabel("prosječna greška (log)")
    ax.legend()
    save(fig, "e1a_sirina")


def e1b():
    data = read("e1b_depth")
    over = summary(data, "depth", "keys_over_error_bound")
    depths = over.index.to_numpy()
    bottom = 0.05
    fig, (left, right) = plt.subplots(1, 2, figsize=(WIDTH, 2.3), layout="constrained")
    left.plot(depths, data["n_distinct"].iloc[0] * np.exp(-depths), color=MUTED,
              linestyle="--", label=r"granica $n\,e^{-d}$")
    plot_range(left, over[over["mean"] > 0].clip(lower=bottom), label="izmjereno")
    log_axis(left, "y", [0.1, 10, 1000, 100000])
    left.set_ylim(bottom, 3e6)
    left.set_xlim(0.7, 5.5)
    left.legend(loc="upper right")
    left.text(5, bottom * 2, "0", ha="center", color=MUTED)
    left.set_title("(a) ključevi s greškom iznad $\\epsilon N$")
    plot_range(right, summary(data, "depth", "recall_at_k"))
    recall_axis(right, label=False)
    right.set_title("(b) Recall@10")
    for ax in (left, right):
        ax.set_xticks(depths)
        ax.set_xlabel("dubina $d$")
    save(fig, "e1b_dubina")


def e2():
    data = read("e2_shape")
    labels = [f"$d$={d}\n$w$={w}" for d, w in data.groupby("depth")["width"].first().items()]
    x = np.arange(len(labels))
    fig, axes = plt.subplots(3, 1, figsize=(WIDTH * 0.8, 4.5), sharex=True, layout="constrained")
    for ax, column, title in (
        (axes[0], "mean_absolute_error", "(a) prosječna greška"),
        (axes[1], "max_absolute_error", "(b) najveća greška (log)"),
        (axes[2], "recall_at_k", "(c) Recall@10"),
    ):
        plot_range(ax, summary(data, "depth", column), x=x)
        ax.set_title(title)
    axes[0].set_ylim(0)
    axes[0].yaxis.set_major_formatter(FuncFormatter(plain))
    log_axis(axes[1], "y", [1000, 10000, 100000])
    recall_axis(axes[2], label=False)
    axes[2].set_xticks(x, labels)
    save(fig, "e2_oblik")


def e3():
    data = read("e3_skew")
    data["s"] = skew(data)
    data["relative"] = 100 * data["mean_relative_error_heavy"]
    fig, (left, right) = plt.subplots(1, 2, figsize=(WIDTH, 2.3), layout="constrained")
    plot_range(left, summary(data, "s", "recall_at_k"), label="CMS + heap")
    oracle = data.groupby("s")["oracle_recall_at_k"].mean()
    left.plot(oracle.index, oracle, color=ORANGE, linestyle="--", marker="s", markersize=3.5,
              label="oracle")
    recall_axis(left, label=False)
    left.legend(loc="lower right")
    left.set_title("(a) Recall@10")
    relative = summary(data, "s", "relative")
    plot_range(right, relative)
    log_axis(right, "y", [0.1, 1, 10, 100, 1000])
    right.set_ylim(0.1, 2000)
    right.set_title("(b) precijenjenost Top-10, % (log)")
    for ax in (left, right):
        ax.set_xticks(relative.index)
        ax.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:g}".replace(".", ",")))
        ax.set_xlabel("neravnomjernost $s$")
    save(fig, "e3_neravnomjernost")


def e5():
    data = read("e5_order")
    data["s"] = skew(data)
    data["order"] = data["dataset"].str.extract(r"(heavy_\w+)", expand=False).fillna("random")
    orders = {"random": "izmiješano", "heavy_first": "česti na\npočetku",
              "heavy_last": "česti na\nkraju"}
    fig, axes = plt.subplots(1, 2, figsize=(WIDTH, 2.3), sharey=True, layout="constrained")
    for ax, s, panel in zip(axes, (1.0, 0.5), "ab"):
        part = data[data["s"] == s]
        ax.axhline(part["oracle_recall_at_k"].mean(), color=MUTED, linestyle="--",
                   linewidth=1, label="oracle")
        for m, color, marker, shift in ((10, ORANGE, "s", -0.14), (40, BLUE, "o", 0.14)):
            stats = summary(part[part["m"] == m], "order", "recall_at_k").loc[list(orders)]
            x = np.arange(3) + shift
            plot_range(ax, stats, color, f"$M$ = {m}", x=x, linestyle="none", marker=marker)
            side = -1 if shift < 0 else 1
            for xi, mean in zip(x, stats["mean"]):
                ax.annotate(number(mean, 2), (xi, mean),
                            xytext=(3 * side, -8 if mean > 0.9 else 6),
                            textcoords="offset points", fontsize=6.5,
                            ha="right" if side < 0 else "left")
        ax.set_xticks(range(3), orders.values())
        ax.set_xlim(-0.6, 2.6)
        ax.grid(axis="x", visible=False)
        ax.set_title(f"({panel}) $s$ = {plain(s)}")
    recall_axis(axes[0])
    legend_below(fig, axes[0], 3)
    save(fig, "e5_redoslijed")


def e6():
    data = read("e6_memory").sort_values("n_distinct")
    sketch = (data["cms_bytes"] + data["candidates_bytes_lb"]) / 1000
    exact = data["exact_bytes_lb"] / 1000
    fig, ax = plt.subplots(figsize=(WIDTH * 0.8, 2.3), layout="constrained")
    ax.plot(data["n_distinct"], exact, color=ORANGE, marker="s", label="tačno brojanje")
    ax.plot(data["n_distinct"], sketch, color=BLUE, marker="o", label="CMS + kandidati")
    log_axis(ax, "x", data["n_distinct"].tolist())
    log_axis(ax, "y", [10, 100, 1000, 10000])
    ax.set_ylim(8, 20000)
    ax.set_xlabel("broj različitih ključeva (log)")
    ax.set_ylabel("memorija, KB (log)")
    ax.legend(loc="upper left")
    save(fig, "e6_memorija")


def e7():
    fig, (left, right) = plt.subplots(1, 2, figsize=(WIDTH, 2.3), sharey=True,
                                      layout="constrained")
    # A2 je isprekidan i crta se preko E7, da se vide obje linije.
    for name, label, color, marker, line, size in (
        ("e7_speed", "početni kod", MUTED, "^", "-", 7),
        ("a2_speed", "jedno traženje u mapi", ORANGE, "s", ":", 3.5),
        ("update_speed", "jedno heširanje", BLUE, "o", "-", 4),
    ):
        data = read(name)
        data["ns"] = 1e9 * data["process_median_s"] / data["n_total"]
        basic = data[data["dataset"] == "zipf_s1"]
        for ax, series in (
            (left, basic[basic["width"] == 257].groupby("depth")["ns"].median()),
            (right, basic[basic["depth"] == 5].groupby("width")["ns"].median()),
        ):
            ax.plot(series.index, series, color=color, marker=marker, linestyle=line,
                    label=label, markersize=size)
    left.set_xticks([1, 2, 3, 5, 8, 10])
    left.set_xlabel("dubina $d$")
    left.set_title("(a) $w$ = 257")
    left.set_ylabel("ns po elementu")
    left.set_ylim(0, 320)
    log_axis(right, "x", [257, 4099, 65537, 1048583])
    right.set_xlabel("širina $w$ (log)")
    right.set_title("(b) $d$ = 5")
    legend_below(fig, left, 3)
    save(fig, "e7_brzina")


def e8():
    data = read("e8_k")
    data["s"] = skew(data)
    sizes = sorted(data["k"].unique())
    x = np.arange(len(sizes))
    fig, axes = plt.subplots(1, 2, figsize=(WIDTH, 2.3), sharey=True, layout="constrained")
    for ax, s, panel in zip(axes, (1.0, 0.5), "ab"):
        part = data[data["s"] == s]
        plot_range(ax, summary(part, "k", "recall_at_k"), label="CMS + heap", x=x)
        ax.plot(x, part.groupby("k")["oracle_recall_at_k"].mean(), color=ORANGE,
                linestyle="--", marker="s", markersize=3.5, label="oracle")
        ax.set_xticks(x, sizes)
        ax.set_xlabel("veličina liste $K$")
        ax.set_title(f"({panel}) $s$ = {plain(s)}")
    recall_axis(axes[0])
    axes[0].set_ylabel("Recall@$K$")
    axes[0].legend(loc="lower left")
    save(fig, "e8_k")


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    for draw in (e1a, e1b, e2, e3, e5, e6, e7, e8):
        draw()
    print("Slike su u", OUT)
