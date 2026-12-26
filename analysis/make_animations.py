"""Regenerate the GIFs in docs/media/."""
import csv, math, pathlib
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation, PillowWriter
ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / "docs/media"
load = lambda n: list(csv.DictReader(open(ROOT / f"data/{n}.csv")))
P, A = load("paper_table3_passive"), load("paper_table4_active")
BLUE, RED, GREY = "#1f5fd0", "#d0342c", "#777777"
plt.rcParams.update({"font.size": 10, "figure.facecolor": "white"})

def save(fig, fn, frames, name, fps):
    FuncAnimation(fig, fn, frames=frames).save(OUT / name, writer=PillowWriter(fps=fps), dpi=90)
    plt.close(fig)

# 1. Measured spread
fig, ax = plt.subplots(figsize=(7.5, 4))
def spread(i):
    ax.clear(); t = 12 + i * 5
    for rows, c, l in ((P, BLUE, "Passive"), (A, RED, "Active")):
        s = [r for r in rows if int(r["t_s"]) <= t]
        if s: ax.plot([int(r["t_s"]) for r in s], [float(r["dv_mv"]) for r in s], "o-", color=c, label=l)
    ax.set(xlim=(0, 220), ylim=(480, 515), xlabel="Time (s)", ylabel="Rested ΔV (mV)",
           title="Measured cell-voltage spread (paper Tables III and IV)")
    ax.grid(alpha=.3); ax.legend(loc="upper right")
    fig.tight_layout()
save(fig, spread, list(range(40)) + [39] * 10, "results_spread.gif", 10)

# 2. Passive cells over time
fig, ax = plt.subplots(figsize=(7.5, 4))
def bleed(i):
    ax.clear(); r = P[i]
    v = [float(r[f"v{k}"]) for k in range(1, 5)]
    b = ax.bar([f"Cell {k}" for k in range(1, 5)], v, color=[BLUE, BLUE, GREY, BLUE])
    ax.bar_label(b, fmt="%.3f V")
    ax.set(ylim=(3.6, 4.4), title=f"Passive run, rested readings, t = {r['t_s']} s, ΔV = {r['dv_mv']} mV")
    ax.text(.5, -.14, "Blue: selected for bleeding (per paper). Grey: lowest cell. Axis starts at 3.6 V.",
            transform=ax.transAxes, ha="center", fontsize=8)
    fig.tight_layout()
save(fig, bleed, list(range(len(P))) + [len(P) - 1] * 4, "passive_run.gif", 3)

# 3. Flying-capacitor sequence (model)
VA, VB = 4.272, 3.786
al = math.exp(-0.010 / (10 * 470e-6))
STEPS = [("1. Capacitor on upper cell (100 ms)", "a", al * VB, VA),
         ("2. FC- moved, FC+ not yet: shorted (10 ms)", "s", VA, al * VA),
         ("3. Capacitor on lower cell (100 ms)", "b", al * VA, VB),
         ("4. FC+ moved, FC- not yet: shorted (10 ms)", "s", VB, al * VB)]
fig, (ax, bx) = plt.subplots(1, 2, figsize=(7.5, 3.8), gridspec_kw={"width_ratios": [3, 1]})
def fc(i):
    title, pos, v0, v1 = STEPS[(i // 12) % 4]
    frac = min((i % 12) / 8, 1)
    v = v0 + (v1 - v0) * frac
    ax.clear(); ax.axis("off"); ax.set(xlim=(0, 10), ylim=(0, 10))
    for y, n, on in ((6.2, "Upper cell 4.272 V", pos == "a"), (2.2, "Lower cell 3.786 V", pos == "b")):
        ax.add_patch(plt.Rectangle((.5, y), 3.2, 1.8, fc="#dbe8ff" if on else "#eeeeee", ec="black"))
        ax.text(2.1, y + .9, n, ha="center", va="center", fontsize=8)
    ax.add_patch(plt.Rectangle((6.2, 4.2), 3.2, 1.8, fc="#fff0c2", ec="black"))
    ax.text(7.8, 5.1, "470 µF + 10 Ω", ha="center", va="center", fontsize=8)
    if pos == "s":
        ax.plot([7.8, 7.8, 5, 5, 7.8, 7.8], [6, 7, 7, 3, 3, 4.2], color=RED, lw=3)
        ax.text(4.8, 8.8, "Loop closed on shared node: charge lost as heat", color=RED, ha="center", fontsize=9)
    else:
        y = 7.1 if pos == "a" else 3.1
        ax.plot([3.7, 5, 5, 6.2], [y, y, 5.1, 5.1], color=BLUE, lw=3)
    ax.set_title(title, fontsize=10)
    bx.clear(); bx.bar(["Capacitor"], [v], color="#e0a100")
    bx.set(ylim=(0, 4.6), title=f"{v:.2f} V")
    fig.suptitle("Model of the firmware switching sequence (not a measurement)", fontsize=9)
    fig.tight_layout()
save(fig, fc, 48, "switching_cycle.gif", 10)
