"""Generate speedup and memory figures for the report."""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

plt.rcParams.update({
    "font.family": "serif",
    "font.size": 9,
    "axes.titlesize": 9,
    "axes.labelsize": 9,
    "xtick.labelsize": 8,
    "ytick.labelsize": 8,
    "legend.fontsize": 8,
    "figure.dpi": 150,
})

# ── Figure 1: Speedup bar chart ──────────────────────────────────────────────
labels  = ["Chess\n80%", "Chess\n90%", "Chess\n95%",
           "Connect\n95%", "Connect\n99%",
           "Accidents\n80%", "Accidents\n90%", "Accidents\n95%"]
datid    = [1.26, 2.3,  2.5,  1.26, 1.89, 3.45, 1.4,  0.79]
vertical = [25,   11,   4.9,  22.8, 37,   7.8,  2.9,  1.1 ]
parallel = [6.4,  3.1,  1.8,  7.3,  7.2,  3.0,  1.2,  1.1 ]

x = np.arange(len(labels))
w = 0.25

fig, ax = plt.subplots(figsize=(7, 3.2))
b1 = ax.bar(x - w, datid,    w, label="DATID",    color="#4C72B0")
b2 = ax.bar(x,     vertical, w, label="Vertical", color="#DD8452")
b3 = ax.bar(x + w, parallel, w, label="Parallel", color="#55A868")

ax.axhline(1.0, color="black", linewidth=0.8, linestyle="--", label="Apriori baseline")
ax.set_xticks(x)
ax.set_xticklabels(labels)
ax.set_ylabel("Speedup over Apriori (×)")
ax.set_title("Speedup of Each Algorithm over Classical Apriori")
ax.legend(loc="upper right", framealpha=0.9)
ax.set_ylim(0, 42)
ax.yaxis.grid(True, linestyle=":", alpha=0.6)
ax.set_axisbelow(True)

fig.tight_layout()
fig.savefig("speedup.pdf", bbox_inches="tight")
fig.savefig("speedup.png", bbox_inches="tight")
print("saved speedup.pdf")

# ── Figure 2: Memory grouped bar chart ───────────────────────────────────────
mem_labels  = ["Chess 80%", "Connect 95%", "Connect 99%", "Accidents 80%"]
mem_apriori  = [4.8,   40.9,   5.5,   6.0]
mem_datid    = [5.5,   41.9,   7.4,   9.1]
mem_vertical = [59.1,  2753.0, 119.5, 16.3]
mem_parallel = [4.8,   53.1,   5.8,   6.2]

x2 = np.arange(len(mem_labels))

fig2, (ax_main, ax_inset) = plt.subplots(1, 2, figsize=(7, 3.2),
                                          gridspec_kw={"width_ratios": [3, 1]})

# Main chart — all except Connect 95% Vertical (too large, breaks scale)
mask = [0, 2, 3]   # Chess 80%, Connect 99%, Accidents 80%
ml   = [mem_labels[i] for i in mask]
x3   = np.arange(len(ml))

for ax_, mi, title in [(ax_main, mask, "Memory Usage (excl. Connect 95% Vertical)")]:
    ax_.bar(x3 - 1.5*w, [mem_apriori[i]  for i in mi], w, label="Apriori",  color="#4C72B0")
    ax_.bar(x3 - 0.5*w, [mem_datid[i]    for i in mi], w, label="DATID",    color="#DD8452")
    ax_.bar(x3 + 0.5*w, [mem_vertical[i] for i in mi], w, label="Vertical", color="#55A868")
    ax_.bar(x3 + 1.5*w, [mem_parallel[i] for i in mi], w, label="Parallel", color="#C44E52")
    ax_.set_xticks(x3)
    ax_.set_xticklabels(ml, fontsize=8)
    ax_.set_ylabel("Peak memory (MB)")
    ax_.set_title(title, fontsize=8)
    ax_.legend(fontsize=7, loc="upper right")
    ax_.yaxis.grid(True, linestyle=":", alpha=0.6)
    ax_.set_axisbelow(True)

# Inset — Connect 95% only (to show the Vertical spike)
ci = 1
xc = np.arange(4)
ax_inset.bar(xc, [mem_apriori[ci], mem_datid[ci], mem_vertical[ci], mem_parallel[ci]],
             color=["#4C72B0","#DD8452","#55A868","#C44E52"])
ax_inset.set_xticks(xc)
ax_inset.set_xticklabels(["Apr.", "DATID", "Vert.", "Par."], fontsize=7)
ax_inset.set_title("Connect 95%\n(full scale)", fontsize=8)
ax_inset.set_ylabel("MB", fontsize=8)
ax_inset.yaxis.grid(True, linestyle=":", alpha=0.6)
ax_inset.set_axisbelow(True)

fig2.tight_layout()
fig2.savefig("memory.pdf", bbox_inches="tight")
fig2.savefig("memory.png", bbox_inches="tight")
print("saved memory.pdf")
