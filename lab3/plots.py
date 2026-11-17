"""Wykresy i tabele LaTeX na podstawie wyników testów funkcji skrótu (results.json)."""

import argparse
import json
import math
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

COLORS = {
    "SHA-256": "tab:blue",
    "SHA3-256": "tab:orange",
    "Ascon-Hash256": "tab:green",
    "XOR-fold": "tab:gray",
}
DATASETS = {"random": "losowe", "counter": "licznik", "low_weight": "niska waga"}
PREDICTORS = {
    "majority": "P1: stała (częstszy bit)",
    "input_bit": "P2: bit wiadomości",
    "next_bit": "P3: następny bit",
    "previous_digest": "P4: poprzedni skrót",
}
DIGEST_BITS = 256


def by_dataset(items, dataset):
    return next(x for x in items if x["dataset"] == dataset)


def binom_pmf(n):
    k = np.arange(n + 1)
    ln = (
        math.lgamma(n + 1)
        - np.array([math.lgamma(x + 1) + math.lgamma(n - x + 1) for x in k])
        - n * math.log(2)
    )
    return k, np.exp(ln)


def tex_p(p):
    if p is None:
        return "n/d"
    if p < 1e-4:
        return r"$<10^{-4}$"
    s = f"{p:.3f}" if p >= 0.001 else f"{p:.1e}"
    return r"\textbf{" + s + "}" if p < 0.01 else s


def tex_name(f):
    return f["name"] + ("$^{*}$" if not f["cryptographic"] else "")


def fmt_size(b):
    if b >= 1 << 20:
        return f"{b >> 20} MiB"
    if b >= 1 << 10:
        return f"{b >> 10} KiB"
    return f"{b} B"


def write_table(path: Path, lines):
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


# ---------------------------------------------------------------------------
# Test odległości Hamminga


def plot_hamming(data, out: Path):
    crypto = [f for f in data["functions"] if f["cryptographic"]]
    k, pmf = binom_pmf(DIGEST_BITS)
    fig, axes = plt.subplots(1, len(crypto), figsize=(14, 4), sharey=True)
    for ax, f in zip(axes, crypto):
        h = by_dataset(f["hamming"], "random")
        hist = np.array(h["histogram"], dtype=float) / h["pairs"]
        ax.bar(k, hist, width=1.0, color=COLORS[f["name"]], alpha=0.6,
               label="obserwowany")
        ax.plot(k, pmf, "k-", lw=1.2, label="B(256, 1/2)")
        ax.axvline(h["mean"], color="red", ls="--", lw=1,
                   label=f"średnia = {h['mean']:.2f}")
        ax.set_xlim(90, 166)
        ax.set_title(f["name"])
        ax.set_xlabel("odległość Hamminga [bit]")
        ax.grid(alpha=0.3)
        ax.legend(fontsize=8)
    axes[0].set_ylabel("częstość")
    fig.suptitle("Rozkład odległości Hamminga H(m) i H(m ⊕ e_i), zbiór losowy")
    fig.tight_layout()
    fig.savefig(out / "hamming_hist.png", dpi=150)
    plt.close(fig)

    fig, axes = plt.subplots(1, len(crypto), figsize=(14, 4), sharey=True)
    for ax, f in zip(axes, crypto):
        s = by_dataset(f["hamming"], "random")["sac"]
        edges = np.array(s["z_hist_edges"])
        counts = np.array(s["z_hist"][1:-1], dtype=float)
        total = sum(s["z_hist"])
        centers = (edges[:-1] + edges[1:]) / 2
        width = edges[1] - edges[0]
        expected = total * width * np.exp(-centers**2 / 2) / math.sqrt(2 * math.pi)
        ax.bar(centers, counts, width=width, color=COLORS[f["name"]], alpha=0.6,
               label="obserwowany")
        ax.plot(centers, expected, "k-", lw=1.2, label="N(0, 1)")
        ax.set_yscale("log")
        ax.set_ylim(0.5, None)
        ax.set_title(f["name"])
        ax.set_xlabel("$z_{ij}$")
        ax.grid(alpha=0.3)
        ax.legend(fontsize=8)
    axes[0].set_ylabel("liczba komórek macierzy SAC")
    fig.suptitle("Kryterium SAC: rozkład statystyk $z_{ij}$ (512 × 256 komórek), "
                 "zbiór losowy")
    fig.tight_layout()
    fig.savefig(out / "sac_z_hist.png", dpi=150)
    plt.close(fig)


def table_hamming(data, out: Path):
    lines = [
        r"\begin{tabular}{llrrrrrrrr}",
        r"\toprule",
        r"Funkcja & Zbiór & Par & Średnia & $\sigma$ & Min & Maks & "
        r"$p_{B(256,\frac12)}$ & SAC $\max|p_{ij}-\frac12|$ & $p_\text{SAC}$ \\",
        r"\midrule",
    ]
    for f in data["functions"]:
        for h in f["hamming"]:
            lines.append(
                f"{tex_name(f)} & {DATASETS[h['dataset']]} & {h['pairs']} & "
                f"{h['mean']:.3f} & {h['stddev']:.3f} & {h['min']} & {h['max']} & "
                f"{tex_p(h['binomial_fit']['p'])} & {h['sac']['max_dev']:.4f} & "
                f"{tex_p(h['sac']['chi2']['p'])} \\\\"
            )
        lines.append(r"\midrule" if f is not data["functions"][-1] else r"\bottomrule")
    lines.append(r"\end{tabular}")
    write_table(out / "hamming.tex", lines)


# ---------------------------------------------------------------------------
# Test predykcji bitów


def plot_ones(data, out: Path):
    funcs = data["functions"]
    datasets = list(DATASETS)
    fig, axes = plt.subplots(len(funcs), len(datasets), figsize=(14, 2.3 * len(funcs)),
                             sharex=True)
    for r, f in enumerate(funcs):
        for c, ds in enumerate(datasets):
            ax = axes[r][c]
            p = by_dataset(f["prediction"], ds)
            frac = np.array(p["ones_fraction"])
            band = 3 * 0.5 / math.sqrt(p["samples"])
            ax.axhspan(0.5 - band, 0.5 + band, color="k", alpha=0.12, lw=0)
            ax.plot(range(DIGEST_BITS), frac, ".", ms=2.5, color=COLORS[f["name"]])
            ax.axhline(0.5, color="k", lw=0.6)
            if f["cryptographic"]:
                ax.set_ylim(0.5 - 2.2 * band, 0.5 + 2.2 * band)
            else:
                ax.set_ylim(-0.05, 1.05)
            ax.grid(alpha=0.3)
            if r == 0:
                ax.set_title(f"zbiór: {DATASETS[ds]} (N = {p['samples']})")
            if c == 0:
                ax.set_ylabel(f"{f['name']}\nP(bit = 1)")
            if r == len(funcs) - 1:
                ax.set_xlabel("pozycja bitu skrótu")
    fig.suptitle("Rozkład jedynek na pozycjach skrótu (szare pole: 1/2 ± 3σ)")
    fig.tight_layout()
    fig.savefig(out / "ones_positions.png", dpi=150)
    plt.close(fig)


def plot_prediction(data, out: Path, dataset="counter"):
    crypto = [f for f in data["functions"] if f["cryptographic"]]
    fig, axes = plt.subplots(2, 2, figsize=(14, 7), sharex=True, sharey=True)
    for ax, (pid, title) in zip(axes.flat, PREDICTORS.items()):
        band = None
        for f in crypto:
            p = by_dataset(f["prediction"], dataset)
            pr = next(x for x in p["predictors"] if x["name"] == pid)
            band = 3 * 0.5 / math.sqrt(p["test"])
            ax.plot(range(DIGEST_BITS), pr["accuracy"], ".", ms=3,
                    color=COLORS[f["name"]],
                    label=f"{f['name']} (śr. {pr['mean_accuracy']:.4f})")
        ax.axhspan(0.5 - band, 0.5 + band, color="k", alpha=0.12, lw=0)
        ax.axhline(0.5, color="k", lw=0.6)
        ax.set_title(title)
        ax.grid(alpha=0.3)
        ax.legend(fontsize=8, loc="upper right")
    for ax in axes[1]:
        ax.set_xlabel("pozycja bitu skrótu")
    for ax in axes[:, 0]:
        ax.set_ylabel("trafność na zbiorze testowym")
    fig.suptitle(f"Trafność predykcji bitów skrótu, zbiór: {DATASETS[dataset]} "
                 "(szare pole: 1/2 ± 3σ)")
    fig.tight_layout()
    fig.savefig(out / "prediction_accuracy.png", dpi=150)
    plt.close(fig)


def table_ones(data, out: Path):
    lines = [
        r"\begin{tabular}{llrrrrr}",
        r"\toprule",
        r"Funkcja & Zbiór & $N$ & $\min P(1)$ & $\max P(1)$ & $\max|z_j|$ & "
        r"$p_{\chi^2(256)}$ \\",
        r"\midrule",
    ]
    for f in data["functions"]:
        for p in f["prediction"]:
            lines.append(
                f"{tex_name(f)} & {DATASETS[p['dataset']]} & {p['samples']} & "
                f"{min(p['ones_fraction']):.4f} & {max(p['ones_fraction']):.4f} & "
                f"{p['ones_max_abs_z']:.2f} & {tex_p(p['ones_chi2']['p'])} \\\\"
            )
        lines.append(r"\midrule" if f is not data["functions"][-1] else r"\bottomrule")
    lines.append(r"\end{tabular}")
    write_table(out / "ones.tex", lines)


def table_prediction(data, out: Path):
    head = " & ".join(rf"\multicolumn{{2}}{{c}}{{{t.split(':')[0]}}}"
                      for t in PREDICTORS.values())
    rules = " ".join(rf"\cmidrule(lr){{{3 + 2 * i}-{4 + 2 * i}}}"
                     for i in range(len(PREDICTORS)))
    lines = [
        r"\begin{tabular}{ll" + "rr" * len(PREDICTORS) + "}",
        r"\toprule",
        rf" & & {head} \\",
        rules,
        r"Funkcja & Zbiór & " + " & ".join([r"śr. [\%]", r"maks. [\%]"] * len(PREDICTORS))
        + r" \\",
        r"\midrule",
    ]
    for f in data["functions"]:
        for p in f["prediction"]:
            cells = []
            for pid in PREDICTORS:
                pr = next(x for x in p["predictors"] if x["name"] == pid)
                mean = f"{100 * pr['mean_accuracy']:.2f}"
                mx = f"{100 * pr['max_accuracy']:.2f}"
                if pr["p_mean"] < 0.01:
                    mean = r"\textbf{" + mean + "}"
                if pr["p_max"] < 0.01:
                    mx = r"\textbf{" + mx + "}"
                cells += [mean, mx]
            lines.append(f"{tex_name(f)} & {DATASETS[p['dataset']]} & "
                         + " & ".join(cells) + r" \\")
        lines.append(r"\midrule" if f is not data["functions"][-1] else r"\bottomrule")
    lines.append(r"\end{tabular}")
    write_table(out / "prediction.tex", lines)


# ---------------------------------------------------------------------------
# Test serii


def plot_runs(data, out: Path, dataset="counter"):
    funcs = data["functions"]
    crypto = [f for f in funcs if f["cryptographic"]]
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(14, 4.5))
    for f in funcs:
        rl = by_dataset(f["runs"], dataset)["run_lengths"]
        obs = np.array(rl["ones"]) + np.array(rl["zeros"])
        k = np.arange(1, len(obs) + 1)
        ax1.plot(k, np.maximum(obs, 0.5), "o-", ms=3, color=COLORS[f["name"]],
                 label=f["name"])
    rl = by_dataset(crypto[0]["runs"], dataset)["run_lengths"]
    exp = np.array(rl["expected_ones"]) + np.array(rl["expected_zeros"])
    ax1.plot(np.arange(1, len(exp) + 1), exp, "k--", lw=1, label="oczekiwana")
    ax1.set_yscale("log")
    ax1.set_xticks(range(1, 21))
    ax1.set_xlabel("długość serii (ostatni punkt: ≥ 20)")
    ax1.set_ylabel("liczba serii")
    ax1.set_title(f"Liczba serii o danej długości, zbiór: {DATASETS[dataset]}")
    ax1.grid(alpha=0.3)
    ax1.legend(fontsize=8)

    for i, f in enumerate(crypto):
        rl = by_dataset(f["runs"], dataset)["run_lengths"]
        obs = np.array(rl["ones"]) + np.array(rl["zeros"])
        exp = np.array(rl["expected_ones"]) + np.array(rl["expected_zeros"])
        k = np.arange(1, len(obs) + 1) + (i - 1) * 0.15
        ax2.errorbar(k, obs / exp, yerr=3 / np.sqrt(exp), fmt="o", ms=3, capsize=2,
                     color=COLORS[f["name"]], label=f["name"])
    ax2.axhline(1, color="k", lw=0.8)
    ax2.set_ylim(0.5, 1.5)
    ax2.set_xticks(range(1, 21))
    ax2.set_xlabel("długość serii (ostatni punkt: ≥ 20)")
    ax2.set_ylabel("obserwowana / oczekiwana (±3σ)")
    ax2.set_title("Stosunek do wartości oczekiwanej (funkcje kryptograficzne)")
    ax2.grid(alpha=0.3)
    ax2.legend(fontsize=8)
    fig.tight_layout()
    fig.savefig(out / "run_lengths.png", dpi=150)
    plt.close(fig)

    k, pmf = binom_pmf(DIGEST_BITS - 1)
    fig, axes = plt.subplots(1, len(crypto), figsize=(14, 4), sharey=True)
    for ax, f in zip(axes, crypto):
        pd = by_dataset(f["runs"], dataset)["per_digest"]
        hist = np.array(pd["runs_hist"], dtype=float) / pd["count"]
        ax.bar(np.arange(len(hist)), hist, width=1.0, color=COLORS[f["name"]],
               alpha=0.6, label="obserwowany")
        ax.plot(k + 1, pmf, "k-", lw=1.2, label="1 + B(255, 1/2)")
        ax.set_xlim(90, 166)
        ax.set_title(f"{f['name']} (zaliczone: {100 * pd['pass_rate']:.2f}%)")
        ax.set_xlabel("liczba serii w 256-bitowym skrócie")
        ax.grid(alpha=0.3)
        ax.legend(fontsize=8)
    axes[0].set_ylabel("częstość")
    fig.suptitle(f"Liczba serii w pojedynczym skrócie, zbiór: {DATASETS[dataset]}")
    fig.tight_layout()
    fig.savefig(out / "digest_runs_hist.png", dpi=150)
    plt.close(fig)


def table_runs(data, out: Path):
    lines = [
        r"\begin{tabular}{llrrrrrrr}",
        r"\toprule",
        r" & & \multicolumn{4}{c}{Cały ciąg bitów} & \multicolumn{3}{c}{Pojedyncze skróty} \\",
        r"\cmidrule(lr){3-6} \cmidrule(lr){7-9}",
        r"Funkcja & Zbiór & $V_n - \mathrm{E}[V_n]$ & $p$ & $p_\text{dł.}$ & "
        r"Najdł. & Zaliczone [\%] & $p_{V}$ \\",
        r"\midrule",
    ]
    for f in data["functions"]:
        for r in f["runs"]:
            s, rl, pd = r["stream"], r["run_lengths"], r["per_digest"]
            p_stream = s["p"] if s["prerequisite_ok"] else None
            rate = f"{100 * pd['pass_rate']:.2f}"
            if not pd["pass_rate_low"] <= pd["pass_rate"] <= pd["pass_rate_high"]:
                rate = r"\textbf{" + rate + "}"
            lines.append(
                f"{tex_name(f)} & {DATASETS[r['dataset']]} & "
                f"{s['runs'] - s['expected_runs']:+.0f} & {tex_p(p_stream)} & "
                f"{tex_p(rl['fit']['p'])} & {s['longest_run']} & {rate} & "
                f"{tex_p(pd['runs_fit']['p'])} \\\\"
            )
        lines.append(r"\midrule" if f is not data["functions"][-1] else r"\bottomrule")
    lines.append(r"\end{tabular}")
    write_table(out / "runs.tex", lines)


# ---------------------------------------------------------------------------
# Czas haszowania


def plot_timing(data, out: Path):
    crypto = [f for f in data["functions"] if f["cryptographic"] and f["timing"]]
    if not crypto:
        return
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(14, 4.5))
    for f in crypto:
        sizes = [t["size_bytes"] for t in f["timing"]]
        med = [t["per_hash"]["median_ns"] for t in f["timing"]]
        lo = [t["per_hash"]["min_ns"] for t in f["timing"]]
        hi = [t["per_hash"]["p95_ns"] for t in f["timing"]]
        thr = [t["throughput_mib_s"] for t in f["timing"]]
        c = COLORS[f["name"]]
        ax1.plot(sizes, med, "o-", color=c, label=f["name"])
        ax1.fill_between(sizes, lo, hi, color=c, alpha=0.2)
        ax2.plot(sizes, thr, "o-", color=c, label=f["name"])
    for ax in (ax1, ax2):
        ax.set_xscale("log", base=2)
        ax.set_xticks(sizes, [fmt_size(s) for s in sizes], rotation=30)
        ax.set_xlabel("rozmiar wiadomości")
        ax.grid(alpha=0.3, which="both")
        ax.legend()
    ax1.set_yscale("log")
    ax1.set_ylabel("czas haszowania [ns] (mediana, pole: min–p95)")
    ax1.set_title("Czas obliczenia skrótu")
    ax2.set_ylabel("przepustowość [MiB/s]")
    ax2.set_title("Przepustowość")
    fig.tight_layout()
    fig.savefig(out / "timing.png", dpi=150)
    plt.close(fig)


def table_timing(data, out: Path):
    funcs = [f for f in data["functions"] if f["timing"]]
    if not funcs:
        return
    head = " & ".join(rf"\multicolumn{{2}}{{c}}{{{tex_name(f)}}}" for f in funcs)
    rules = " ".join(rf"\cmidrule(lr){{{2 + 2 * i}-{3 + 2 * i}}}"
                     for i in range(len(funcs)))
    lines = [
        r"\begin{tabular}{l" + "rr" * len(funcs) + "}",
        r"\toprule",
        rf" & {head} \\",
        rules,
        r"Rozmiar & " + " & ".join(["ns", "MiB/s"] * len(funcs)) + r" \\",
        r"\midrule",
    ]
    for i, t0 in enumerate(funcs[0]["timing"]):
        cells = []
        for f in funcs:
            t = f["timing"][i]
            cells += [f"{t['per_hash']['median_ns']:.1f}", f"{t['throughput_mib_s']:.1f}"]
        lines.append(f"{fmt_size(t0['size_bytes'])} & " + " & ".join(cells) + r" \\")
    lines += [r"\bottomrule", r"\end{tabular}"]
    write_table(out / "timing.tex", lines)


def main():
    here = Path(__file__).resolve().parent
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--input", type=Path, default=here / "results.json")
    p.add_argument("--images", type=Path, default=here / "report" / "images")
    p.add_argument("--tables", type=Path, default=here / "report" / "tables")
    args = p.parse_args()

    data = json.loads(args.input.read_text(encoding="utf-8"))
    args.images.mkdir(parents=True, exist_ok=True)
    args.tables.mkdir(parents=True, exist_ok=True)
    plot_hamming(data, args.images)
    table_hamming(data, args.tables)
    plot_ones(data, args.images)
    plot_prediction(data, args.images)
    table_ones(data, args.tables)
    table_prediction(data, args.tables)
    plot_runs(data, args.images)
    table_runs(data, args.tables)
    plot_timing(data, args.images)
    table_timing(data, args.tables)
    print(f"Wykresy: {args.images}\nTabele: {args.tables}")


if __name__ == "__main__":
    main()
