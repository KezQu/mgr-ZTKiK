"""Wykresy i tabele LaTeX na podstawie wyników benchmarku (results.json)."""

import argparse
import json
from collections import defaultdict
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

KIB = 1024
MIB = 1024 * KIB
COLORS = {
    "RSA-2048": "tab:red",
    "RSA-3072": "tab:orange",
    "RSA-4096": "tab:brown",
    "AES-128": "tab:blue",
    "AES-256": "tab:cyan",
    "3DES-168": "tab:green",
}
FAMILY_TITLES = {"RSA": "RSA", "AES": "AES", "3DES": "3DES"}


def base_name(alg: str) -> str:
    """'AES-128-GCM' -> 'AES-128', 'RSA-2048-OAEP' -> 'RSA-2048'."""
    return "-".join(alg.split("-")[:2])


def fmt_time(ns: float) -> str:
    for unit, div in (("s", 1e9), ("ms", 1e6), ("µs", 1e3)):
        if ns >= div:
            return f"{ns / div:.3g} {unit}"
    return f"{ns:.3g} ns"


def fmt_size(b: int) -> str:
    if b >= MIB:
        return f"{b // MIB} MiB"
    if b >= KIB:
        return f"{b // KIB} KiB"
    return f"{b} B"


def tex_time(ns: float) -> str:
    return fmt_time(ns).replace("µs", r"$\mu$s")


def tex_thr(mbps: float) -> str:
    if mbps >= 100:
        return f"{mbps:,.0f}".replace(",", r"\,")
    return f"{mbps:.3g}"


# ------------------------------------------------------------------ keygen --


def plot_keygen(data, out: Path):
    by_alg = defaultdict(list)
    for r in data["keygen"]:
        by_alg[r["algorithm"]].append(r)

    # 1a. Łączny czas serii vs liczba kluczy (zbiorczo dla wszystkich szyfrów).
    fig, ax = plt.subplots(figsize=(8, 5))
    for alg, rows in by_alg.items():
        rows.sort(key=lambda r: r["count"])
        ax.plot(
            [r["count"] for r in rows],
            [r["series_wall_ns"] / 1e9 for r in rows],
            "o-",
            label=alg,
            color=COLORS.get(alg),
        )
    ax.set_xscale("log")
    ax.set_yscale("log")
    ax.set_xlabel("Liczba generowanych kluczy")
    ax.set_ylabel("Łączny czas generowania serii [s]")
    ax.set_title("Łączny czas generowania kluczy vs liczba kluczy")
    ax.grid(True, which="both", alpha=0.3)
    ax.legend()
    fig.tight_layout()
    fig.savefig(out / "keygen_total.png", dpi=150)
    plt.close(fig)

    # 1b. Czas pojedynczego klucza (średnia / mediana / p95) w ramach każdego szyfru.
    fams = ["RSA", "AES", "3DES"]
    fig, axes = plt.subplots(1, 3, figsize=(15, 4.8))
    for ax, fam in zip(axes, fams):
        for alg, rows in by_alg.items():
            if rows[0]["family"] != fam:
                continue
            rows.sort(key=lambda r: r["count"])
            x = [r["count"] for r in rows]
            unit = 1e6 if fam == "RSA" else 1e3
            c = COLORS.get(alg)
            ax.plot(
                x,
                [r["per_key"]["mean_ns"] / unit for r in rows],
                "o-",
                color=c,
                label=f"{alg} średnia",
            )
            ax.plot(
                x,
                [r["per_key"]["median_ns"] / unit for r in rows],
                "s--",
                color=c,
                label=f"{alg} mediana",
            )
            ax.plot(
                x,
                [r["per_key"]["p95_ns"] / unit for r in rows],
                "^:",
                color=c,
                label=f"{alg} p95",
            )
        ax.set_xscale("log")
        ax.set_xlabel("Liczba kluczy w serii")
        ax.set_ylabel(
            "Czas jednego klucza [ms]"
            if fam == "RSA"
            else "Czas jednego klucza [µs]"
        )
        ax.set_title(FAMILY_TITLES[fam])
        ax.grid(True, which="both", alpha=0.3)
        ax.legend(fontsize=7)
    fig.suptitle("Czas generowania pojedynczego klucza")
    fig.tight_layout()
    fig.savefig(out / "keygen_per_key_family.png", dpi=150)
    plt.close(fig)

    # 1c. Zbiorcze porównanie mediany czasu pojedynczego klucza.
    fig, ax = plt.subplots(figsize=(8, 5))
    for alg, rows in by_alg.items():
        rows.sort(key=lambda r: r["count"])
        x = [r["count"] for r in rows]
        med = [r["per_key"]["median_ns"] / 1e3 for r in rows]
        ax.plot(x, med, "o-", label=f"{alg} (mediana)", color=COLORS.get(alg))
    ax.set_xscale("log")
    ax.set_yscale("log")
    ax.set_xlabel("Liczba kluczy w serii")
    ax.set_ylabel("Czas jednego klucza [µs]")
    ax.set_title("Czas generowania pojedynczego klucza dla wszystkich szyfrów")
    ax.grid(True, which="both", alpha=0.3)
    ax.legend(fontsize=8)
    fig.tight_layout()
    fig.savefig(out / "keygen_per_key_all.png", dpi=150)
    plt.close(fig)


def table_keygen(data, out: Path):
    lines = [
        r"\begin{longtable}{llrrrrr}",
        r"\caption{Czas generowania dla serii kluczy oraz pojedynczego klucza.}\label{tab:keygen}\\",
        r"\toprule",
        r"Algorytm & Liczba kluczy & Średnia & Mediana & p95 & Suma & Czas serii \\",
        r"\midrule\endfirsthead",
        r"\toprule Algorytm & Liczba kluczy & Średnia & Mediana & p95 & Suma & Czas serii \\ \midrule\endhead",
    ]
    prev = None
    for r in data["keygen"]:
        if prev and prev != r["algorithm"]:
            lines.append(r"\midrule")
        prev = r["algorithm"]
        s = r["per_key"]
        lines.append(
            f"{r['algorithm']} & {r['count']:,} & {tex_time(s['mean_ns'])} & {tex_time(s['median_ns'])} & "
            f"{tex_time(s['p95_ns'])} & {tex_time(s['total_ns'])} & {tex_time(r['series_wall_ns'])} \\\\".replace(
                ",", r"\,"
            )
        )
    lines += [r"\bottomrule", r"\end{longtable}"]
    (out / "keygen.tex").write_text("\n".join(lines) + "\n", encoding="utf-8")


# ------------------------------------------------------------------ cipher --


def plot_cipher(data, out: Path):
    by_alg = defaultdict(list)
    for r in data["cipher"]:
        by_alg[r["algorithm"]].append(r)
    for rows in by_alg.values():
        rows.sort(key=lambda r: r["size_bytes"])

    def time_panel(ax, algs, unit, unit_label, title):
        for alg in algs:
            rows = by_alg[alg]
            c = COLORS.get(base_name(alg))
            x = [r["size_bytes"] for r in rows]
            for op, style in (("encrypt", "o-"), ("decrypt", "s--")):
                med = [r[op]["median_ns"] / unit for r in rows]
                lbl = f"{alg} {'szyfr.' if op == 'encrypt' else 'deszyfr.'}"
                ax.plot(x, med, style, color=c, label=lbl, markersize=4)
        ax.set_xscale("log", base=2)
        ax.set_yscale("log")
        ax.set_xlabel("Rozmiar danych [B]")
        ax.set_ylabel(f"Czas (mediana) [{unit_label}]")
        ax.set_title(title)
        ax.grid(True, which="both", alpha=0.3)
        ax.legend(fontsize=7)

    fams = {"AES": [], "3DES": [], "RSA": []}
    for alg, rows in by_alg.items():
        fams[rows[0]["family"]].append(alg)

    # 2a. W ramach szyfru.
    fig, axes = plt.subplots(1, 3, figsize=(16, 5))
    for ax, fam in zip(axes, ["AES", "3DES", "RSA"]):
        time_panel(ax, fams[fam], 1e3, "µs", fam)
    fig.suptitle("Czas szyfrowania i deszyfrowania vs rozmiar danych")
    fig.tight_layout()
    fig.savefig(out / "cipher_time_family.png", dpi=150)
    plt.close(fig)

    # 2b. Zbiorczo.
    fig, ax = plt.subplots(figsize=(9, 6))
    time_panel(
        ax,
        list(by_alg),
        1e3,
        "µs",
        "Czas szyfrowania i deszyfrowania vs rozmiar danych dla wszystkich szyfrów",
    )
    fig.tight_layout()
    fig.savefig(out / "cipher_time_all.png", dpi=150)
    plt.close(fig)

    # 3. Przepustowość (MiB/s) na podstawie mediany.
    fig, axes = plt.subplots(1, 2, figsize=(15, 5.5))
    for ax, op, title in (
        (axes[0], "encrypt", "Szyfrowanie"),
        (axes[1], "decrypt", "Deszyfrowanie"),
    ):
        for alg, rows in by_alg.items():
            x = [r["size_bytes"] for r in rows]
            thr = [
                r["size_bytes"] / MIB / (r[op]["median_ns"] / 1e9) for r in rows
            ]
            ax.plot(
                x,
                thr,
                "o-",
                label=alg,
                color=COLORS.get(base_name(alg)),
                markersize=4,
            )
        ax.set_xscale("log", base=2)
        ax.set_yscale("log")
        ax.set_xlabel("Rozmiar danych [B]")
        ax.set_ylabel("Przepustowość [MiB/s] (z mediany)")
        ax.set_title(f"{title} – przepustowość vs rozmiar danych")
        ax.grid(True, which="both", alpha=0.3)
        ax.legend(fontsize=8)
    fig.tight_layout()
    fig.savefig(out / "throughput.png", dpi=150)
    plt.close(fig)


def table_cipher(data, out: Path):
    head = (
        r"Algorytm & Rozmiar & \multicolumn{3}{c}{Szyfrowanie} & \multicolumn{3}{c}{Deszyfrowanie} & MiB/s \\"
        r" & & średnia & mediana & p95 & średnia & mediana & p95 & (enc/dec) \\"
    )
    lines = [
        r"{\footnotesize",
        r"\setlength{\tabcolsep}{3pt}",
        r"\begin{longtable}{llrrrrrrr}",
        r"\caption{Czasy szyfrowania i deszyfrowania oraz przepustowość.}\label{tab:cipher}\\",
        r"\toprule",
        head,
        r"\midrule\endfirsthead",
        r"\toprule",
        head,
        r"\midrule\endhead",
    ]
    prev = None
    for r in data["cipher"]:
        if prev and prev != r["algorithm"]:
            lines.append(r"\midrule")
        prev = r["algorithm"]
        e, d = r["encrypt"], r["decrypt"]
        te = r["size_bytes"] / MIB / (e["median_ns"] / 1e9)
        td = r["size_bytes"] / MIB / (d["median_ns"] / 1e9)
        lines.append(
            f"{r['algorithm']} & {fmt_size(r['size_bytes'])} & {tex_time(e['mean_ns'])} & {tex_time(e['median_ns'])} & "
            f"{tex_time(e['p95_ns'])} & {tex_time(d['mean_ns'])} & {tex_time(d['median_ns'])} & "
            f"{tex_time(d['p95_ns'])} & {tex_thr(te)} / {tex_thr(td)} \\\\"
        )
    lines += [r"\bottomrule", r"\end{longtable}", "}"]
    (out / "cipher.tex").write_text("\n".join(lines) + "\n", encoding="utf-8")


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
    if data["keygen"]:
        plot_keygen(data, args.images)
        table_keygen(data, args.tables)
    if data["cipher"]:
        plot_cipher(data, args.images)
        table_cipher(data, args.tables)
    print(f"Wykresy: {args.images}\nTabele: {args.tables}")


if __name__ == "__main__":
    main()
