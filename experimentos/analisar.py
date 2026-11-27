#!/usr/bin/env python3
"""
analisar.py — gera tabelas e gráficos do Tema 1 a partir dos CSVs brutos.

Lê (sem modificar) os arquivos de dados/:
    <so>_matriz.csv      matriz do enunciado (obrigatória)
    <so>_varredura.csv   varredura de duração da seção crítica (opcional)

Gera em experimentos/:
    resumo_matriz.csv            média, desvio padrão e CV por configuração
    resumo_varredura.csv         idem para a varredura
    fig1_vazao_vs_threads.png    gráfico obrigatório (1)
    fig2_cruzamento_<so>.png     gráfico obrigatório (2), um por plataforma
    fig3_razao_vs_duracao.png    em que duração o spinlock deixa de compensar
    resumo.md                    números-chave em texto (para relatório e vídeo)

Uso:  python3 experimentos/analisar.py        (a partir da raiz do repositório)
Requer: pandas, matplotlib, numpy
"""
from pathlib import Path
import math
import sys

import numpy as np
import pandas as pd
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter, FixedLocator, NullLocator

RAIZ = Path(__file__).resolve().parent.parent
DADOS = RAIZ / "dados"
SAIDA = RAIZ / "experimentos"

# Cor = primitiva (identidade fixa); estilo de linha + marcador = SO.
COR = {"mutex": "#257de0", "spin": "#f47230"}
NOME_PRIM = {"mutex": "mutex", "spin": "spinlock"}
ESTILO_SO = {"linux": ("-", "o"), "windows": ("--", "s"), "freebsd": (":", "^")}
NOME_SO = {"linux": "Linux", "windows": "Windows", "freebsd": "FreeBSD"}
ORDEM_SECAO = ["curta", "media", "longa"]
NOME_SECAO = {"curta": "Seção curta (só o incremento)",
              "media": "Seção média (~1 µs)",
              "longa": "Seção longa (~100 µs)"}

plt.rcParams.update({
    "figure.dpi": 150, "savefig.dpi": 200, "font.size": 9,
    "axes.spines.top": False, "axes.spines.right": False,
    "axes.grid": True, "grid.color": "#e6e6e6", "grid.linewidth": 0.6,
    "axes.edgecolor": "#9c9c9c", "axes.labelcolor": "#333333",
    "xtick.color": "#555555", "ytick.color": "#555555",
    "legend.frameon": False,
})

AVISOS = []


def avisar(msg):
    AVISOS.append(msg)
    print("AVISO:", msg, file=sys.stderr)


def carregar(sufixo):
    arqs = sorted(DADOS.glob(f"*_{sufixo}.csv"))
    if not arqs:
        return None
    df = pd.concat([pd.read_csv(a) for a in arqs], ignore_index=True)
    df["tempo_s"] = df["tempo_ns"] / 1e9
    return df


def validar(df, nome):
    ruins = df[df["contador_ok"] != 1]
    if len(ruins):
        avisar(f"{nome}: {len(ruins)} execução(ões) com contador errado — investigar antes de usar.")
    chaves = ["so", "primitiva", "threads", "secao", "secao_us_alvo"]
    n = df.groupby(chaves).size()
    poucos = n[n < 30]
    if len(poucos):
        avisar(f"{nome}: {len(poucos)} configuração(ões) com menos de 30 repetições.")


def resumir(df):
    chaves = ["so", "secao", "secao_us_alvo", "primitiva", "threads"]
    g = df.groupby(chaves)
    r = g.agg(n=("rep", "count"),
              aquisicoes=("aquisicoes", "first"),
              vazao_media=("vazao_aq_s", "mean"),
              vazao_dp=("vazao_aq_s", "std"),
              tempo_medio_s=("tempo_s", "mean"),
              tempo_dp_s=("tempo_s", "std"),
              uso_cpu_medio_pct=("uso_cpu_pct", "mean")).reset_index()
    r["vazao_cv_pct"] = 100 * r["vazao_dp"] / r["vazao_media"]
    return r


def cruzamentos(x, a, b):
    """Pontos onde a curva a - b troca de sinal (interpolação linear em log2 de x)."""
    pts = []
    d = np.asarray(a, float) - np.asarray(b, float)
    lx = np.log2(np.asarray(x, float))
    for i in range(len(d) - 1):
        if d[i] == 0:
            pts.append(float(x[i]))
        elif d[i] * d[i + 1] < 0:
            t = d[i] / (d[i] - d[i + 1])
            pts.append(float(2 ** (lx[i] + t * (lx[i + 1] - lx[i]))))
    return pts


def fmt_vazao(v):
    if v >= 1e6:
        return f"{v / 1e6:.2f} M aq/s"
    if v >= 1e3:
        return f"{v / 1e3:.1f} mil aq/s"
    return f"{v:.0f} aq/s"


def _fmt_eixo(v, _pos=None):
    if v >= 1e6:
        return f"{v / 1e6:g} M"
    if v >= 1e3:
        return f"{v / 1e3:g} mil"
    return f"{v:g}"


def eixo_threads(ax, ths):
    ax.set_xscale("log", base=2)
    ax.set_xticks(ths)
    ax.set_xticklabels([str(t) for t in ths])
    ax.minorticks_off()


# --------------------------------------------------------------------------
# Figura 1 — vazão x número de threads
# --------------------------------------------------------------------------
def fig1(res, sos):
    fig, axes = plt.subplots(1, 3, figsize=(11, 3.6))
    for ax, sec in zip(axes, ORDEM_SECAO):
        sub = res[res["secao"] == sec]
        for so in sos:
            ls, mk = ESTILO_SO.get(so, ("-", "o"))
            for prim in ["mutex", "spin"]:
                s = sub[(sub["so"] == so) & (sub["primitiva"] == prim)].sort_values("threads")
                if s.empty:
                    continue
                ax.errorbar(s["threads"], s["vazao_media"], yerr=s["vazao_dp"],
                            color=COR[prim], linestyle=ls, marker=mk, markersize=4,
                            linewidth=1.6, capsize=2, elinewidth=0.8,
                            label=f"{NOME_PRIM[prim]} — {NOME_SO.get(so, so)}")
        ths = sorted(sub["threads"].unique())
        eixo_threads(ax, ths)
        ax.set_yscale("log")
        ax.set_title(NOME_SECAO[sec], fontsize=9.5)
        ax.set_xlabel("Número de threads (N)")
    for ax in axes:
        ax.yaxis.set_major_formatter(FuncFormatter(_fmt_eixo))
        ax.yaxis.set_minor_formatter(FuncFormatter(lambda v, p: ""))
    axes[0].set_ylabel("Vazão (aquisições/s, escala log)")
    h, l = axes[0].get_legend_handles_labels()
    fig.legend(h, l, loc="lower center", ncol=4, bbox_to_anchor=(0.5, -0.02))
    fig.suptitle("Vazão × número de threads (média ± desvio padrão, 30 repetições)", fontsize=10.5)
    fig.tight_layout(rect=(0, 0.08, 1, 0.95))
    caminho = SAIDA / "fig1_vazao_vs_threads.png"
    fig.savefig(caminho, bbox_inches="tight")
    plt.close(fig)
    return caminho


# --------------------------------------------------------------------------
# Figura 2 — ponto de cruzamento spin x mutex, por plataforma
# --------------------------------------------------------------------------
def fig2(res, so):
    fig, axes = plt.subplots(1, 3, figsize=(11, 3.4))
    achados = {}
    ls, mk = ESTILO_SO.get(so, ("-", "o"))
    for ax, sec in zip(axes, ORDEM_SECAO):
        sub = res[(res["so"] == so) & (res["secao"] == sec)]
        m = sub[sub["primitiva"] == "mutex"].sort_values("threads")
        s = sub[sub["primitiva"] == "spin"].sort_values("threads")
        if m.empty or s.empty:
            continue
        for prim, d in (("mutex", m), ("spin", s)):
            ax.errorbar(d["threads"], d["vazao_media"], yerr=d["vazao_dp"], color=COR[prim],
                        linestyle=ls, marker=mk, markersize=4, linewidth=1.6, capsize=2,
                        elinewidth=0.8, label=NOME_PRIM[prim])
            ult = d.iloc[-1]
            ax.annotate(NOME_PRIM[prim], (ult["threads"], ult["vazao_media"]),
                        xytext=(4, 0), textcoords="offset points", fontsize=8,
                        color="#333333", va="center")
        ths = list(m["threads"])
        pts = cruzamentos(ths, s["vazao_media"].values, m["vazao_media"].values)
        achados[sec] = (pts, m, s)
        for p in pts:
            ax.axvline(p, color="#555555", linewidth=0.9, linestyle=":")
            ax.annotate(f"cruzam em N ≈ {p:.1f}", (p, ax.get_ylim()[1]), xytext=(3, -10),
                        textcoords="offset points", fontsize=8, color="#333333")
        if not pts:
            melhor = "spinlock" if (s["vazao_media"].values > m["vazao_media"].values).all() else "mutex"
            ax.text(0.03, 0.04, f"sem cruzamento: {melhor} sempre maior",
                    transform=ax.transAxes, fontsize=8, color="#333333")
        eixo_threads(ax, ths)
        ax.set_xlim(min(ths) / 1.3, max(ths) * 1.9)
        ax.set_title(NOME_SECAO[sec], fontsize=9.5)
        ax.set_xlabel("Número de threads (N)")
    for ax in axes:
        ax.yaxis.set_major_formatter(FuncFormatter(_fmt_eixo))
    axes[0].set_ylabel("Vazão (aquisições/s)")
    h, l = axes[0].get_legend_handles_labels()
    fig.legend(h, l, loc="lower center", ncol=2, bbox_to_anchor=(0.5, -0.02))
    fig.suptitle(f"{NOME_SO.get(so, so)}: onde as curvas de spinlock e mutex se cruzam", fontsize=10.5)
    fig.tight_layout(rect=(0, 0.08, 1, 0.95))
    caminho = SAIDA / f"fig2_cruzamento_{so}.png"
    fig.savefig(caminho, bbox_inches="tight")
    plt.close(fig)
    return caminho, achados


# --------------------------------------------------------------------------
# Figura 3 — razão spin/mutex x duração da seção crítica (varredura)
# --------------------------------------------------------------------------
TONS_N = ["#9dc8f7", "#519ced", "#2370cd", "#0e3d7e"]   # rampa ordinal de um tom


def fig3(resv, sos):
    fig, axes = plt.subplots(1, len(sos), figsize=(5.5 * len(sos), 3.6), squeeze=False)
    achados = {}
    for ax, so in zip(axes[0], sos):
        sub = resv[resv["so"] == so]
        ns = sorted(sub["threads"].unique())
        for cor, n in zip(TONS_N[-len(ns):], ns):
            m = sub[(sub["threads"] == n) & (sub["primitiva"] == "mutex")].sort_values("secao_us_alvo")
            s = sub[(sub["threads"] == n) & (sub["primitiva"] == "spin")].sort_values("secao_us_alvo")
            if m.empty or s.empty:
                continue
            x = m["secao_us_alvo"].values
            razao = s["vazao_media"].values / m["vazao_media"].values
            ax.plot(x, razao, color=cor, marker="o", markersize=4, linewidth=1.6, label=f"N = {n}")
            ax.annotate(f"N={n}", (x[-1], razao[-1]), xytext=(4, 0), textcoords="offset points",
                        fontsize=8, color="#333333", va="center")
            achados[(so, n)] = (cruzamentos(x, razao, np.ones_like(razao)), x, razao)
        ax.axhline(1.0, color="#555555", linewidth=0.9, linestyle="--")
        ax.text(0.02, 1.0, " spin = mutex", transform=ax.get_yaxis_transform(),
                fontsize=8, color="#555555", va="bottom")
        ax.set_xscale("log")
        ax.set_yscale("log")
        ax.yaxis.set_major_locator(FixedLocator([0.0625, 0.125, 0.25, 0.5, 1, 2, 4, 8, 16]))
        ax.yaxis.set_minor_locator(NullLocator())
        ax.yaxis.set_major_formatter(FuncFormatter(lambda v, p: f"{v:g}×"))
        ax.xaxis.set_major_formatter(FuncFormatter(lambda v, p: f"{v:g}"))
        ax.set_xlabel("Duração da seção crítica (µs, escala log)")
        ax.set_title(NOME_SO.get(so, so), fontsize=9.5)
    axes[0][0].set_ylabel("Vazão spinlock / vazão mutex\n(> 1: spinlock compensa)")
    h, l = axes[0][0].get_legend_handles_labels()
    fig.legend(h, l, loc="lower center", ncol=len(l), bbox_to_anchor=(0.5, -0.02))
    fig.suptitle("Em que duração de seção crítica o spinlock deixa de compensar", fontsize=10.5)
    fig.tight_layout(rect=(0, 0.08, 1, 0.94))
    caminho = SAIDA / "fig3_razao_vs_duracao.png"
    fig.savefig(caminho, bbox_inches="tight")
    plt.close(fig)
    return caminho, achados


# --------------------------------------------------------------------------
def ler_sistema(so):
    p = DADOS / f"sistema_{so}.txt"
    if not p.exists():
        return None
    linhas = [l.strip() for l in p.read_text(encoding="utf-8", errors="replace").splitlines()]
    chave = ("Model name", "Nome", "Name", "Linux", "Caption", "Version", "NumberOf",
             "ns_por_iter", "governor", "Plano", "Power Scheme", "gcc", "cl ")
    return [l for l in linhas if l and any(k in l for k in chave)][:10]


def main():
    SAIDA.mkdir(exist_ok=True)
    df = carregar("matriz")
    if df is None:
        sys.exit("Nenhum dados/*_matriz.csv encontrado. Rode primeiro experimentos/run_linux.sh "
                 "e experimentos/run_windows.ps1.")
    validar(df, "matriz")
    df = df[df["contador_ok"] == 1]
    sos = [s for s in ["linux", "windows", "freebsd"] if s in set(df["so"])]
    res = resumir(df)
    res.round(4).to_csv(SAIDA / "resumo_matriz.csv", index=False)

    md = ["# Resumo automático dos experimentos", "",
          "Gerado por `experimentos/analisar.py` a partir dos CSVs em `dados/`. "
          "Não editar à mão: rode o script de novo.", ""]

    for so in sos:
        info = ler_sistema(so)
        if info:
            md += [f"## Máquina — {NOME_SO.get(so, so)}", ""] + [f"- `{l}`" for l in info] + [""]

    md += ["## Tamanho da amostra", ""]
    n_min = int(res["n"].min())
    md += [f"- {len(res)} configurações; menor número de repetições numa configuração: **{n_min}**.",
           f"- Maior coeficiente de variação da vazão: **{res['vazao_cv_pct'].max():.1f}%** "
           f"({res.loc[res['vazao_cv_pct'].idxmax(), ['so','primitiva','secao','threads']].to_dict()}).", ""]

    # duração efetiva da seção (N=1, mutex): tempo por aquisição
    md += ["## Duração efetiva da seção crítica (N = 1, mutex)", "",
           "| SO | seção | alvo (µs) | medido por aquisição (µs) |", "|---|---|---|---|"]
    for so in sos:
        for sec in ORDEM_SECAO:
            r = res[(res.so == so) & (res.secao == sec) & (res.primitiva == "mutex") & (res.threads == 1)]
            if not r.empty:
                r = r.iloc[0]
                md.append(f"| {NOME_SO.get(so, so)} | {sec} | {r.secao_us_alvo:g} | "
                          f"{1e6 * r.tempo_medio_s / r.aquisicoes:.3f} |")
    md.append("")

    print("figura:", fig1(res, sos))

    md += ["## Vazão (média ± desvio padrão)", ""]
    for so in sos:
        caminho, achados = fig2(res, so)
        print("figura:", caminho)
        md += [f"### {NOME_SO.get(so, so)}", "",
               "| seção | N | mutex | spinlock | spin/mutex | CPU mutex | CPU spin |",
               "|---|---|---|---|---|---|---|"]
        for sec in ORDEM_SECAO:
            sub = res[(res.so == so) & (res.secao == sec)]
            for n in sorted(sub.threads.unique()):
                m = sub[(sub.threads == n) & (sub.primitiva == "mutex")].iloc[0]
                s = sub[(sub.threads == n) & (sub.primitiva == "spin")].iloc[0]
                md.append(f"| {sec} | {n} | {fmt_vazao(m.vazao_media)} ± {100*m.vazao_dp/m.vazao_media:.0f}% "
                          f"| {fmt_vazao(s.vazao_media)} ± {100*s.vazao_dp/s.vazao_media:.0f}% "
                          f"| {s.vazao_media / m.vazao_media:.2f}× | {m.uso_cpu_medio_pct:.0f}% "
                          f"| {s.uso_cpu_medio_pct:.0f}% |")
        md += ["", "Cruzamento das curvas (gráfico 2):", ""]
        for sec in ORDEM_SECAO:
            if sec not in achados:
                continue
            pts, m, s = achados[sec]
            if pts:
                txt = ", ".join(f"N ≈ {p:.1f}" for p in pts)
                md.append(f"- seção {sec}: spinlock e mutex se cruzam em {txt}.")
            else:
                melhor = "spinlock" if (s.vazao_media.values > m.vazao_media.values).all() else "mutex"
                md.append(f"- seção {sec}: sem cruzamento; {melhor} tem vazão maior em todo N.")
            v1 = m[m.threads == m.threads.min()].vazao_media.iloc[0]
            vN = m[m.threads == m.threads.max()].vazao_media.iloc[0]
            s1 = s[s.threads == s.threads.min()].vazao_media.iloc[0]
            sN = s[s.threads == s.threads.max()].vazao_media.iloc[0]
            md.append(f"  - de N={m.threads.min()} para N={m.threads.max()}: mutex {vN / v1:.2f}×, "
                      f"spinlock {sN / s1:.2f}× a vazão inicial.")
        md.append("")

    dv = carregar("varredura")
    if dv is not None:
        validar(dv, "varredura")
        dv = dv[dv["contador_ok"] == 1]
        resv = resumir(dv)
        resv.round(4).to_csv(SAIDA / "resumo_varredura.csv", index=False)
        sosv = [s for s in ["linux", "windows", "freebsd"] if s in set(dv["so"])]
        caminho, achados = fig3(resv, sosv)
        print("figura:", caminho)
        md += ["## Varredura: em que duração o spinlock deixa de compensar (gráfico 3)", ""]
        for (so, n), (pts, x, razao) in sorted(achados.items()):
            if pts:
                txt = ", ".join(f"{p:.2g} µs" for p in pts)
                md.append(f"- {NOME_SO.get(so, so)}, N={n}: razão spin/mutex cruza 1 em {txt} "
                          f"(de {razao[0]:.2f}× em {x[0]:g} µs para {razao[-1]:.2f}× em {x[-1]:g} µs).")
            else:
                lado = "spinlock melhor" if (razao > 1).all() else "mutex melhor"
                md.append(f"- {NOME_SO.get(so, so)}, N={n}: sem cruzamento ({lado} em toda a faixa; "
                          f"razão de {razao.min():.2f}× a {razao.max():.2f}×).")
        md.append("")

    if AVISOS:
        md += ["## Avisos", ""] + [f"- {a}" for a in AVISOS] + [""]

    (SAIDA / "resumo.md").write_text("\n".join(md), encoding="utf-8")
    print("resumo:", SAIDA / "resumo.md")


if __name__ == "__main__":
    main()
