#!/usr/bin/env python3
"""Uso: python3 analisar_openmp.py resultados_openmp.csv [--n0-weak 1000000] [--graficos DIR]
Agrega repeticoes pela MEDIANA. T1 de referencia = baseline sequencial."""
import argparse, csv, statistics, sys
from collections import defaultdict

def carregar(caminhos):
    grupos, erros = defaultdict(list), 0
    for cam in caminhos:
        with open(cam, newline="") as f:
            for row in csv.DictReader(f):
                if row["correto"] != "OK":
                    erros += 1
                    continue
                chave = (row["versao"], row["cenario"], int(row["n"]), int(row["threads"]))
                grupos[chave].append(float(row["tempo_segundos"]))
    if erros:
        print(f"AVISO: {erros} linha(s) com ERRO ignorada(s)", file=sys.stderr)
    return {k: statistics.median(v) for k, v in grupos.items()}

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("csvs", nargs="+")
    ap.add_argument("--n0-weak", type=int, default=1_000_000)
    ap.add_argument("--graficos", metavar="DIR", default=None)
    args = ap.parse_args()
    t = carregar(args.csvs)
    cenarios = sorted({k[1] for k in t})

    print("\n## Escalabilidade forte (n fixo)\n")
    print("| cenario | n | threads | tempo (s) | speedup | eficiencia |")
    print("|---|---|---|---|---|---|")
    for cen in cenarios:
        ns = sorted({k[2] for k in t if k[1] == cen and k[0] == "sequencial"})
        for n in ns:
            t1 = t.get(("sequencial", cen, n, 1))
            if t1 is None: continue
            for th in sorted({k[3] for k in t if k[0] == "openmp" and k[1] == cen and k[2] == n}):
                tp = t[("openmp", cen, n, th)]
                s = t1 / tp
                print(f"| {cen} | {n} | {th} | {tp:.6f} | {s:.3f} | {s/th:.3f} |")

    print("\n## Escalabilidade fraca (n = n0 * threads, n0 = %d)\n" % args.n0_weak)
    print("| cenario | threads | n | tempo (s) | eficiencia fraca |")
    print("|---|---|---|---|---|")
    for cen in cenarios:
        t1 = t.get(("sequencial", cen, args.n0_weak, 1))
        if t1 is None:
            print(f"| {cen} | - | - | - | baseline n0 ausente |"); continue
        for th in sorted({k[3] for k in t if k[0] == "openmp" and k[1] == cen
                          and k[2] == args.n0_weak * k[3]}):
            tp = t[("openmp", cen, args.n0_weak * th, th)]
            print(f"| {cen} | {th} | {args.n0_weak*th} | {tp:.6f} | {t1/tp:.3f} |")

    if args.graficos:
        try:
            import matplotlib
            matplotlib.use("Agg")
            import matplotlib.pyplot as plt
            from pathlib import Path
            Path(args.graficos).mkdir(parents=True, exist_ok=True)
            for cen in cenarios:
                ns = sorted({k[2] for k in t if k[1] == cen and k[0] == "sequencial"})
                fig, ax = plt.subplots()
                for n in ns:
                    t1 = t.get(("sequencial", cen, n, 1))
                    if t1 is None: continue
                    ths = sorted({k[3] for k in t if k[0] == "openmp" and k[1] == cen and k[2] == n})
                    ax.plot(ths, [t1 / t[("openmp", cen, n, th)] for th in ths],
                            marker="o", label=f"n={n:,}")
                ax.plot([1, max(ths)], [1, max(ths)], "k--", label="ideal")
                ax.set(xlabel="threads", ylabel="speedup", title=f"Speedup forte — {cen}")
                ax.legend(); fig.savefig(f"{args.graficos}/speedup_{cen}.png", dpi=150); plt.close(fig)
            print(f"\nGraficos salvos em {args.graficos}/", file=sys.stderr)
        except ImportError:
            print("matplotlib ausente; graficos ignorados", file=sys.stderr)

if __name__ == "__main__":
    main()
