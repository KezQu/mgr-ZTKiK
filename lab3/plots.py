"""Wykresy na podstawie wyników testów statystycznych funkcji skrótu (results.json)."""

import argparse
import json
import math
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

COLORS = {
    "SHA-256": "tab:blue",
    "SHA3-256": "tab:green",
    "Ascon-Hash256": "tab:red",
}


def binom_pmf(n: int) -> list[float]:
    return [math.comb(n, k) / 2**n for k in range(n + 1)]


def plot_hamming(data: dict, out: Path) -> None:
    variants = [
        ("hamming_msg", "HD(m, H(m)) — wiadomość a skrót"),
        ("hamming_pair", "HD(H(m), H(m')) — m, m' różnią się 1 bitem"),
    ]
    fig, axes = plt.subplots(1, 2, figsize=(12, 4.5), sharey=True)
    for ax, (key, title) in zip(axes, variants):
        for h in data["hashes"]:
            r = h[key]
            if r is None:
                continue
            ax.step(
                range(len(r["histogram"])),
                r["histogram"],
                where="mid",
                color=COLORS.get(h["name"]),
                label=f"{h['name']} (Z={r['z']:.2f})",
            )
        n = data["hashes"][0]["bits"]
        ax.plot(
            range(n + 1),
            [p * data["count"] for p in binom_pmf(n)],
            "k--",
            lw=1,
            label=f"Binom({n}, 1/2)",
        )
        ax.set_xlim(n / 2 - 45, n / 2 + 45)
        ax.set_title(title)
        ax.set_xlabel("Odległość Hamminga [bity]")
        ax.grid(alpha=0.3)
        ax.legend(fontsize=8)
    axes[0].set_ylabel("Liczba par")
    fig.tight_layout()
    fig.savefig(out / "hamming_hist.png", dpi=150)
    plt.close(fig)


def plot_bit_prediction(data: dict, out: Path) -> None:
    hashes = data["hashes"]
    band = data["z_crit"] * 0.5 / math.sqrt(data["count"])
    fig, axes = plt.subplots(
        len(hashes), 1, figsize=(12, 2.6 * len(hashes)), sharex=True
    )
    for ax, h in zip(axes, hashes):
        r = h["bit_prediction_a"]
        po1 = r["po1"]
        ax.bar(
            range(len(po1)),
            [p - 0.5 for p in po1],
            bottom=0.5,
            width=1.0,
            color=COLORS.get(h["name"]),
        )
        ax.axhspan(
            0.5 - band,
            0.5 + band,
            color="gray",
            alpha=0.2,
            label="obszar akceptacji (5%)",
        )
        ax.axhline(0.5, color="k", lw=0.8)
        ax.set_ylabel("$PO_1(i)$")
        ax.set_title(
            f"{h['name']}: pozycje odrzucone {r['failed_positions']}/{h['bits']}",
            fontsize=10,
        )
        ax.legend(loc="upper right", fontsize=8)
    axes[-1].set_xlabel("Pozycja bitu w skrócie $i$")
    fig.tight_layout()
    fig.savefig(out / "bit_prediction.png", dpi=150)
    plt.close(fig)

    fig, ax = plt.subplots(figsize=(7, 4.5))
    bins = [x / 4 for x in range(-20, 21)]
    for h in hashes:
        ax.hist(
            h["bit_prediction_a"]["z"],
            bins=bins,
            histtype="step",
            lw=1.5,
            color=COLORS.get(h["name"]),
            label=h["name"],
        )
    ax.axvspan(
        -data["z_crit"],
        data["z_crit"],
        color="gray",
        alpha=0.15,
        label="|Z| ≤ $Z_{0.975}$",
    )
    ax.set_xlabel("$Z_{pb}$ dla pozycji bitu")
    ax.set_ylabel("Liczba pozycji")
    ax.set_title("Test predykcji bitów — rozkład statystyki Z (zestaw A)")
    ax.legend()
    ax.grid(alpha=0.3)
    fig.tight_layout()
    fig.savefig(out / "bit_prediction_z.png", dpi=150)
    plt.close(fig)


def plot_runs(data: dict, out: Path) -> None:
    fig, axes = plt.subplots(1, 2, figsize=(12, 4.5), sharey=True)
    for ax, key, title in zip(
        axes,
        ("runs_a", "runs_b"),
        ("Zestaw A (losowe)", "Zestaw B (1 bit różnicy)"),
    ):
        for h in data["hashes"]:
            r = h[key]
            edges = [
                r["hist_min"] + i * r["hist_step"]
                for i in range(len(r["z_histogram"]))
            ]
            density = [
                c / (data["count"] * r["hist_step"]) for c in r["z_histogram"]
            ]
            ax.step(
                edges,
                density,
                where="post",
                color=COLORS.get(h["name"]),
                label=f"{h['name']} (odrz. {100 * r['rejected_fraction']:.2f}%)",
            )
        xs = [x / 50 for x in range(-250, 251)]
        ax.plot(
            xs,
            [math.exp(-x * x / 2) / math.sqrt(2 * math.pi) for x in xs],
            "k--",
            lw=1,
            label="N(0, 1)",
        )
        for s in (-1, 1):
            ax.axvline(s * data["z_crit"], color="gray", ls=":")
        ax.set_title(f"Test serii — {title}")
        ax.set_xlabel("$Z_{st}$")
        ax.grid(alpha=0.3)
        ax.legend(fontsize=8)
    axes[0].set_ylabel("Gęstość")
    fig.tight_layout()
    fig.savefig(out / "runs_z_hist.png", dpi=150)
    plt.close(fig)


def plot_timing(data: dict, out: Path) -> None:
    names = [h["name"] for h in data["hashes"]]
    colors = [COLORS.get(n) for n in names]
    fig, axes = plt.subplots(1, 2, figsize=(11, 4))
    metrics = (
        (
            "ns_per_hash",
            f"Czas skrótu wiadomości {data['msg_len']} B [ns]",
            "{:.0f} ns",
        ),
        ("throughput_mib_s", "Przepustowość (16 MiB) [MiB/s]", "{:.0f}"),
    )
    for ax, (key, label, fmt) in zip(axes, metrics):
        vals = [h[key] for h in data["hashes"]]
        bars = ax.bar(names, vals, color=colors)
        ax.bar_label(bars, labels=[fmt.format(v) for v in vals])
        ax.set_ylabel(label)
        ax.grid(axis="y", alpha=0.3)
    fig.suptitle("Wydajność funkcji skrótu")
    fig.tight_layout()
    fig.savefig(out / "timing.png", dpi=150)
    plt.close(fig)


def print_summary(data: dict) -> None:
    zc = data["z_crit"]
    print(
        f"{'Funkcja':<15}{'Z HD(m,H)':>11}{'Z HD(H,H)':>11}{'PB odrz.':>10}{'Serie odrz.':>13}{'ns/skrót':>10}"
    )
    for h in data["hashes"]:
        hm = h["hamming_msg"]["z"] if h["hamming_msg"] else float("nan")
        print(
            f"{h['name']:<15}{hm:>11.3f}{h['hamming_pair']['z']:>11.3f}"
            f"{h['bit_prediction_a']['failed_positions']:>6}/{h['bits']:<3}"
            f"{100 * h['runs_a']['rejected_fraction']:>12.2f}%{h['ns_per_hash']:>10.1f}"
        )
    print(f"Wartość krytyczna Z_0.975 = {zc:.3f}")


def main() -> None:
    here = Path(__file__).parent
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--input", type=Path, default=here / "results.json")
    p.add_argument("--out", type=Path, default=here / "report" / "images")
    args = p.parse_args()

    data = json.loads(args.input.read_text())
    args.out.mkdir(parents=True, exist_ok=True)
    plot_hamming(data, args.out)
    plot_bit_prediction(data, args.out)
    plot_runs(data, args.out)
    plot_timing(data, args.out)
    print_summary(data)
    print(f"Wykresy zapisano w {args.out}")


if __name__ == "__main__":
    main()
