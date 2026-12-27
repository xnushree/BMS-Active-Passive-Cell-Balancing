"""Regenerate the GIFs in docs/media/animations/."""
import csv, math, pathlib
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from PIL import Image
ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / "docs/media/animations"
load = lambda n: list(csv.DictReader(open(ROOT / f"data/{n}.csv")))
P, A = load("paper_table3_passive"), load("paper_table4_active")
BLUE, RED, GREY = "#1f5fd0", "#d0342c", "#777777"
plt.rcParams.update({"font.size": 10, "figure.facecolor": "white"})

FPS = 25
ease = lambda x: x * x * (3 - 2 * x)

def save(fig, draw, n, name, hold=50):
    """Render n frames with one shared palette (no colour flicker) and hold the last frame."""
    frames = []
    for i in range(n):
        draw(i / (n - 1)); fig.canvas.draw()
        frames.append(Image.fromarray(np.asarray(fig.canvas.buffer_rgba())).convert("RGB"))
    w, h = frames[0].size
    sample = Image.new("RGB", (w, h * 4))
    for k in range(4): sample.paste(frames[(n - 1) * k // 3], (0, h * k))
    pal = sample.quantize(colors=128)
    q = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in frames]
    q[0].save(OUT / name, save_all=True, append_images=q[1:], loop=0, optimize=True,
              duration=[1000 // FPS] * (n - 1) + [hold * 40])
    plt.close(fig)

def new(h=4.0, **kw):
    return plt.subplots(figsize=(8, h), dpi=110, **kw)

# 1. Measured spread, drawn as a moving line
fig, ax = new(layout="constrained")
ax.set(xlim=(0, 220), ylim=(480, 515), xlabel="Time (s)", ylabel="Rested ΔV (mV)",
       title="Voltage spread between highest and lowest cell")
ax.grid(alpha=.25); ax.spines[["top", "right"]].set_visible(False)
series = []
for rows, c, label in ((P, BLUE, "Passive"), (A, RED, "Active")):
    t = np.array([float(r["t_s"]) for r in rows]); v = np.array([float(r["dv_mv"]) for r in rows])
    series.append((t, v, ax.plot([], [], color=c, lw=2.5, label=label)[0],
                   ax.plot([], [], "o", color=c, ms=6)[0], ax.plot([], [], "o", color=c, ms=11, alpha=.35)[0]))
ax.legend(loc="upper right", frameon=False)
def spread(p):
    now = 12 + p * (207 - 12)
    for t, v, line, dots, head in series:
        if now < t[0]: continue
        end = min(now, t[-1]); ev = np.interp(end, t, v); m = t <= end
        line.set_data(np.append(t[m], end), np.append(v[m], ev))
        dots.set_data(t[m], v[m]); head.set_data([end], [ev])
save(fig, spread, 150, "results_spread.gif")

# 2. Passive run: change of each cell since the first rested reading
V = np.array([[float(r[f"v{k}"]) for k in range(1, 5)] for r in P])
D = (V - V[0]) * 1000
fig, ax = new(3.6, layout="constrained")
def passive(p):
    x = p * (len(P) - 1); i = min(int(x), len(P) - 2); f = ease(x - i)
    d = D[i] * (1 - f) + D[i + 1] * f
    r = P[int(round(x))]
    ax.clear(); ax.spines[["top", "right", "left"]].set_visible(False)
    ax.barh([f"Cell {k}" for k in range(1, 5)], d, color=[BLUE, BLUE, GREY, BLUE])
    ax.set(xlim=(-25, 14), xlabel="Change since first reading (mV)",
           title=f"Passive run: t = {r['t_s']} s, spread = {r['dv_mv']} mV")
    ax.invert_yaxis(); ax.axvline(0, color="black", lw=.8); ax.grid(axis="x", alpha=.25)
    for k in range(4):
        ax.text(3, k, f"{float(r[f'v{k+1}']):.3f} V", va="center")
    ax.text(13.5, 2, "lowest cell", va="center", ha="right", color=GREY, fontsize=8)
save(fig, passive, 160, "passive_run.gif")

# 3. Flying-capacitor sequence (model, with the gaps slowed down)
VA, VB, TAU = 4.272, 3.786, 10 * 470e-6
al = math.exp(-0.010 / TAU)
STEPS = [("1. Charging from the upper cell", "a", al * VB, VA, 0.100),
         ("2. Between positions: shorted", "s", VA, 0, 0.010),
         ("3. Connected to the lower cell", "b", al * VA, VB, 0.100),
         ("4. Between positions: shorted", "s", VB, 0, 0.010)]
def volt(step, f):
    _, _, v0, target, dur = STEPS[step]
    return target + (v0 - target) * math.exp(-f * dur / TAU)
N = 60                                              # frames per step
trace = [volt(s, j / (N - 1)) for s in range(4) for j in range(N)]
fig, (ax, bx) = new(4.6, nrows=2, gridspec_kw={"height_ratios": [2.2, 1]}, layout="constrained")
def cycle(p):
    i = int(round(p * (4 * N - 1))); step, j = divmod(i, N)
    title, pos, *_ = STEPS[step]; v = trace[i]
    ax.clear(); ax.axis("off"); ax.set(xlim=(0, 10), ylim=(0, 6)); ax.set_title(title)
    for y, label, on in ((3.7, "Upper cell\n4.272 V", pos == "a"), (.5, "Lower cell\n3.786 V", pos == "b")):
        ax.add_patch(plt.Rectangle((.4, y), 2.6, 1.6, fc="#dbe8ff" if on else "#eeeeee", ec="#333333"))
        ax.text(1.7, y + .8, label, ha="center", va="center", fontsize=9)
    ax.add_patch(plt.Rectangle((6.6, 2.0), 2.8, 2.0, fc="#fff8e6", ec="#333333"))
    ax.add_patch(plt.Rectangle((6.6, 2.0), 2.8, 2.0 * v / 4.4, fc="#f2b705", ec="none"))
    ax.text(8, 3, f"470 µF\n{v:.2f} V", ha="center", va="center", fontsize=9)
    if pos == "s":
        path = np.array([(8, 4), (8, 5.2), (5, 5.2), (5, .8), (8, .8), (8, 2)]); color = RED
        ax.text(5.2, 5.55, "charge is lost as heat", color=RED, fontsize=9, ha="center")
    else:
        y = 4.5 if pos == "a" else 1.3
        path = np.array([(3, y), (5, y), (5, 3), (6.6, 3)]); color = BLUE
    ax.plot(path[:, 0], path[:, 1], color=color, lw=3, solid_joinstyle="round")
    if pos == "a" or pos == "s": travel = path
    else: travel = path[::-1] if v > VB else path
    seg = np.r_[0, np.cumsum(np.hypot(*np.diff(travel, axis=0).T))]
    for k in range(4):                              # moving dots show current direction
        s = ((j / 30 + k / 4) % 1) * seg[-1]
        ax.plot(np.interp(s, seg, travel[:, 0]), np.interp(s, seg, travel[:, 1]), "o", color=color, ms=7)
    bx.clear(); bx.plot(trace, color="#cccccc", lw=1.5); bx.plot(trace[:i + 1], color="#d99a00", lw=2.2)
    bx.plot(i, v, "o", color="#d99a00")
    bx.set(xlim=(0, 4 * N), ylim=(0, 4.8), xticks=[], ylabel="Capacitor (V)")
    bx.set_xlabel("One cycle (model; short gaps stretched for visibility)", fontsize=8)
    bx.spines[["top", "right"]].set_visible(False)
save(fig, cycle, 4 * N, "switching_cycle.gif", hold=1)
