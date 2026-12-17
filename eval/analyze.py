import sys, collections, math, json
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

import os
OUT = sys.argv[1] if len(sys.argv) > 1 else "eval/results"; FIG = sys.argv[2] if len(sys.argv) > 2 else "eval/figures"
os.makedirs(FIG, exist_ok=True)
POL = {0: "Round Robin", 1: "FIFO", 2: "SJF"}
COL = {0: "#257de0", 1: "#f47230", 2: "#00b894"}
TXT, SUB, GRID = "#191919", "#666666", "#e6e6e6"
WLS = ["uniform", "mixed", "convoy", "iomix", "stream"]
WLN = {"uniform": "uniform", "mixed": "mixed", "convoy": "convoy", "iomix": "CPU+I/O", "stream": "stream", "burst": "burst", "arrivals": "arrivals"}

rows = []
import os
for p, fn in [(q, f) for q in (0, 1, 2) for f in (f"raw_p{q}.log", f"stream_p{q}.log", f"extra_p{q}.log")]:
    if not os.path.exists(f"{OUT}/{fn}"): continue
    for ln in open(f"{OUT}/{fn}", errors="ignore"):
        if ln.startswith("D "):
            f = ln.split()
            if len(f) != 14: continue
            try:
                rows.append(dict(pol=int(f[1]), wl=f[2], rep=int(f[3]), idx=int(f[4]), kind=f[5],
                                 len=int(f[6]), ta=int(f[8]) / 1000, resp=int(f[9]) / 1000,
                                 cpu=int(f[10]) / 1000, wait=int(f[11]) / 1000,
                                 sleep=int(f[12]) / 1000, ns=int(f[13])))
            except ValueError:
                pass

def tcrit(n):
    try:
        from scipy import stats
        return stats.t.ppf(0.975, n - 1)
    except Exception:
        return 2.2 if n >= 10 else 2.8

def agg(sel, key):
    """per-rep mean of key over rows in sel -> (mean, ci95, n)"""
    by = collections.defaultdict(list)
    for r in sel: by[r["rep"]].append(r[key])
    v = np.array([np.mean(x) for x in by.values()])
    if len(v) < 2: return (v.mean() if len(v) else float("nan"), 0, len(v))
    return v.mean(), tcrit(len(v)) * v.std(ddof=1) / math.sqrt(len(v)), len(v)

def sel(pol, wl, **kw):
    return [r for r in rows if r["pol"] == pol and r["wl"] == wl and all(r[k] == v for k, v in kw.items())]

reps = {p: len({r["rep"] for r in rows if r["pol"] == p and r["wl"] == "stream"}) for p in POL}
print("complete reps per policy (stream workload):", reps)

plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 8, "axes.edgecolor": SUB,
                     "axes.labelcolor": TXT, "xtick.color": TXT, "ytick.color": TXT,
                     "axes.spines.top": False, "axes.spines.right": False})

def style(ax):
    ax.grid(axis="y", color=GRID, lw=0.6); ax.set_axisbelow(True)

def grouped(ax, key, title, ylabel, wls=WLS, filt=None):
    w = 0.26; x = np.arange(len(wls))
    for i, p in enumerate((0, 1, 2)):
        m, c = [], []
        for wl in wls:
            s = sel(p, wl); s = filt(s) if filt else s
            a = agg(s, key); m.append(a[0]); c.append(a[1])
        ax.bar(x + (i - 1) * w, m, w * 0.92, yerr=c, color=COL[p], label=POL[p],
               error_kw=dict(lw=0.8, capsize=1.5, ecolor=TXT))
    ax.set_xticks(x); ax.set_xticklabels([WLN[k] for k in wls], fontsize=7)
    ax.set_ylim(0, ax.get_ylim()[1] * 1.18)
    ax.set_title(title, fontsize=8.5, loc="left", color=TXT); ax.set_ylabel(ylabel); style(ax)

fig, axs = plt.subplots(1, 2, figsize=(7.2, 2.5))
grouped(axs[0], "ta", "(a) Average turnaround time", "ms")
grouped(axs[1], "wait", "(b) Average waiting time", "ms")
axs[0].legend(frameon=False, fontsize=7, loc="upper right", ncol=3, columnspacing=1, handlelength=1.2)
fig.tight_layout(); fig.savefig(f"{FIG}/fig1_avg.png", dpi=220); plt.close(fig)

fig, axs = plt.subplots(1, 2, figsize=(7.2, 2.5))
ax = axs[0]
lens = sorted({r["len"] for r in rows if r["wl"] == "mixed"})
for p in (0, 1, 2):
    m = []; c = []
    for L in lens:
        a = agg(sel(p, "mixed", len=L), "wait"); m.append(a[0]); c.append(a[1])
    ax.errorbar(lens, m, yerr=c, color=COL[p], lw=1.6, marker="o", ms=4, capsize=2, label=POL[p])
ax.set_xlabel("job length (units of 10M loop iterations)"); ax.set_ylabel("waiting time (ms)")
ax.set_title("(a) Waiting time vs. job length (mixed)", fontsize=8.5, loc="left"); style(ax)
ax.legend(frameon=False, fontsize=7, loc="upper left")
grouped(axs[1], "resp", "(b) Average response time", "ms")
fig.tight_layout(); fig.savefig(f"{FIG}/fig2_len_resp.png", dpi=220); plt.close(fig)

NS = [6, 12, 24, 48]
fig, axs = plt.subplots(1, 3, figsize=(7.2, 2.4))
def sweep(ax, key, flt, title, ylabel):
    for p in (0, 1, 2):
        m, c = [], []
        for n in NS:
            a = agg(flt(sel(p, f"stream{n}")), key); m.append(a[0]); c.append(a[1])
        ax.errorbar(NS, m, yerr=c, color=COL[p], lw=1.6, marker="o", ms=4, capsize=2, label=POL[p])
    ax.set_xlabel("short jobs arriving (N)"); ax.set_ylabel(ylabel)
    ax.set_title(title, fontsize=8, loc="left"); ax.set_xticks(NS); style(ax)
sweep(axs[0], "wait", lambda s_: [r for r in s_ if r["idx"] == 0], "(a) Long job: waiting time", "ms")
axs[0].legend(frameon=False, fontsize=7, loc="upper left")
sweep(axs[1], "ta", lambda s_: [r for r in s_ if r["idx"] > 0], "(b) Short jobs: mean turnaround", "ms")
def bars3(ax, vals, title, ylabel):
    for i, p in enumerate((0, 1, 2)):
        ax.bar(i, vals[p][0], 0.7, yerr=vals[p][1], color=COL[p], error_kw=dict(lw=0.8, capsize=2, ecolor=TXT))
    ax.set_xticks(range(3)); ax.set_xticklabels([POL[p].replace("Round Robin", "RR") for p in (0, 1, 2)])
    ax.set_title(title, fontsize=8, loc="left"); ax.set_ylabel(ylabel); style(ax)
bars3(axs[2], {p: agg(sel(p, "iomix", kind="I"), "ta") for p in POL}, "(c) I/O-bound job: turnaround", "ms")
fig.tight_layout(); fig.savefig(f"{FIG}/fig3_starve_io.png", dpi=220); plt.close(fig)

XW = ["burst", "arrivals"]
fig, axs = plt.subplots(1, 2, figsize=(3.45, 2.3))
grouped(axs[0], "ta", "(a) Avg. turnaround", "ms", wls=XW)
grouped(axs[1], "wait", "(b) Avg. waiting", "ms", wls=XW)
axs[0].legend(frameon=False, fontsize=6, loc="upper right")
fig.tight_layout(); fig.savefig(f"{FIG}/fig4_extra.png", dpi=250); plt.close(fig)

summ = {}
for wl in WLS + XW:
    for p in (0, 1, 2):
        s = sel(p, wl)
        summ[(wl, p)] = {k: agg(s, k) for k in ("ta", "wait", "resp")}
        summ[(wl, p)]["max_wait"] = (np.mean([max(r["wait"] for r in s if r["rep"] == k) for k in {r["rep"] for r in s}]), 0, 0)
        summ[(wl, p)]["max_ta"] = (np.mean([max(r["ta"] for r in s if r["rep"] == k) for k in {r["rep"] for r in s}]), 0, 0)
with open(f"{FIG}/summary.txt", "w") as f:
    f.write("workload policy ta(ci) wait(ci) resp(ci) max_wait max_ta  [ms]\n")
    for wl in WLS + XW:
        for p in (0, 1, 2):
            d = summ[(wl, p)]
            f.write(f"{wl:8s} {POL[p]:11s} {d['ta'][0]:8.0f}±{d['ta'][1]:<5.0f} {d['wait'][0]:8.0f}±{d['wait'][1]:<5.0f} "
                    f"{d['resp'][0]:8.0f}±{d['resp'][1]:<5.0f} {d['max_wait'][0]:8.0f} {d['max_ta'][0]:8.0f}\n")
    f.write("\nstream: long wait / long ta / short mean ta\n")
    for p in (0, 1, 2):
        f.write(f"{POL[p]:11s} {agg(sel(p,'stream',idx=0),'wait')[0]:8.0f} {agg(sel(p,'stream',idx=0),'ta')[0]:8.0f} "
                f"{agg([r for r in sel(p,'stream') if r['idx']>0],'ta')[0]:8.0f}\n")
    f.write("\nstream sweep (N shorts): long wait | long ta | short mean ta\n")
    for p in (0, 1, 2):
        for n in NS:
            q = sel(p, f"stream{n}")
            if q:
                f.write(f"{POL[p]:11s} N={n:2d} {agg([r for r in q if r['idx']==0],'wait')[0]:8.0f} {agg([r for r in q if r['idx']==0],'ta')[0]:8.0f} {agg([r for r in q if r['idx']>0],'ta')[0]:8.0f}\n")
    f.write("\niomix: I/O job ta / cpu job ta / io sleep / io nsched\n")
    for p in (0, 1, 2):
        f.write(f"{POL[p]:11s} {agg(sel(p,'iomix',kind='I'),'ta')[0]:8.0f} {agg(sel(p,'iomix',kind='C'),'ta')[0]:8.0f} "
                f"{agg(sel(p,'iomix',kind='I'),'sleep')[0]:8.0f} {agg(sel(p,'iomix',kind='I'),'ns')[0]:6.1f}\n")
    f.write("\nmixed wait by length (ms)\nlen   " + "  ".join(f"{POL[p]:>11s}" for p in POL) + "\n")
    for L in lens:
        f.write(f"{L:3d}   " + "  ".join(f"{agg(sel(p,'mixed',len=L),'wait')[0]:11.0f}" for p in POL) + "\n")
    f.write("\nnsched mean per job, uniform: " + ", ".join(f"{POL[p]}={np.mean([r['ns'] for r in sel(p,'uniform')]):.1f}" for p in POL) + "\n")
print(open(f"{FIG}/summary.txt").read())
