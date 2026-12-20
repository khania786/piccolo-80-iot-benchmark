"""Creates the banner and the four result charts used in README.md.
All numbers below are measured values from this project:
  - PC: bench.exe (two runs), results shown in screenshots/fig05 and the report
  - Arduino Uno: Wokwi Serial Monitor and Arduino IDE builds
Run:  python make_charts.py     (needs: pip install matplotlib)
"""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch

NAVY, TEAL, TEAL_L, AMBER, SLATE, GRID = "#0F2A43", "#0D9488", "#99F6E4", "#F59E0B", "#64748B", "#E2E8F0"
plt.rcParams.update({"font.family": "DejaVu Sans", "axes.spines.top": False, "axes.spines.right": False,
                     "axes.edgecolor": SLATE, "axes.labelcolor": NAVY, "xtick.color": NAVY, "ytick.color": NAVY})

def card(fig):
    fig.patch.set_facecolor("white")

# ---------------- Chart 1: one block, PC vs Uno (log scale) ----------------
fig, ax = plt.subplots(figsize=(8, 4.6), dpi=150); card(fig)
labels = ["PC\n(run 1)", "PC\n(run 2)", "Arduino Uno\n(simulated)"]
vals = [1.0386, 1.0508, 855.57]
bars = ax.bar(labels, vals, color=[TEAL, TEAL, AMBER], width=0.55)
ax.set_yscale("log"); ax.set_ylim(0.3, 3000)
ax.set_ylabel("Time for one 8-byte block (µs, log scale)")
ax.set_title("One Piccolo-80 block: PC vs Arduino Uno", color=NAVY, fontweight="bold", loc="left")
ax.yaxis.grid(True, color=GRID); ax.set_axisbelow(True)
for b, v in zip(bars, vals):
    ax.text(b.get_x() + b.get_width() / 2, v * 1.25, f"{v:,.2f} µs", ha="center", fontweight="bold", color=NAVY)
ax.annotate("about 800 times slower", xy=(1.70, 300), xytext=(0.55, 90), color=SLATE, fontsize=10,
            arrowprops=dict(arrowstyle="->", color=SLATE))
fig.text(0.01, 0.01, "Sources: bench.exe on the PC; Wokwi Serial Monitor for the Uno.", fontsize=7.5, color=SLATE)
fig.tight_layout(rect=(0, 0.03, 1, 1)); fig.savefig("chart1_block_time.png"); plt.close(fig)

# ---------------- Chart 2: Uno memory use vs capacity ----------------
fig, ax = plt.subplots(figsize=(8, 3.6), dpi=150); card(fig)
rows = [("Flash (program code)", 1182, 32256), ("RAM (working memory)", 118, 2048)]
for i, (name, used, cap) in enumerate(rows):
    y = len(rows) - 1 - i
    ax.barh(y, 100, color=GRID, height=0.5)
    ax.barh(y, used / cap * 100, color=TEAL, height=0.5)
    ax.text(100, y + 0.38, f"{used:,} of {cap:,} bytes  ({used / cap * 100:.1f}%)", ha="right", color=NAVY, fontweight="bold", fontsize=10)
ax.set_yticks([1, 0]); ax.set_yticklabels([r[0] for r in rows])
ax.set_xlim(0, 100); ax.set_ylim(-0.5, 1.8)
ax.set_xlabel("Share of the Arduino Uno's capacity (%)")
ax.set_title("What Piccolo-80 costs on an Arduino Uno", color=NAVY, fontweight="bold", loc="left")
fig.text(0.01, 0.01, "Sources: Arduino IDE builds (cipher_only minus baseline sketch).", fontsize=7.5, color=SLATE)
fig.tight_layout(rect=(0, 0.04, 1, 1)); fig.savefig("chart2_uno_memory.png"); plt.close(fig)

# ---------------- Chart 3: cipher only vs full demo sketch ----------------
fig, axs = plt.subplots(1, 2, figsize=(8, 4.2), dpi=150); card(fig)
for ax, title, a, b, unit in [(axs[0], "Flash (bytes)", 1182, 8838, ""), (axs[1], "RAM (bytes)", 118, 379, "")]:
    bars = ax.bar(["Piccolo-80\nonly", "Full demo\nsketch"], [a, b], color=[TEAL, SLATE], width=0.55)
    ax.set_title(title, color=NAVY, fontweight="bold")
    ax.yaxis.grid(True, color=GRID); ax.set_axisbelow(True)
    ax.set_ylim(0, b * 1.18)
    for bar, v in zip(bars, [a, b]):
        ax.text(bar.get_x() + bar.get_width() / 2, v + b * 0.02, f"{v:,}", ha="center", fontweight="bold", color=NAVY)
fig.suptitle("The cipher is a small part of the demo program (Arduino Uno)", color=NAVY, fontweight="bold", x=0.02, ha="left")
fig.text(0.01, 0.01, "Full sketch total includes Arduino system code, Serial printing, number formatting and the benchmark code.", fontsize=7.5, color=SLATE)
fig.tight_layout(rect=(0, 0.04, 1, 0.94)); fig.savefig("chart3_cipher_vs_demo.png"); plt.close(fig)

# ---------------- Chart 4: PC CTR throughput, two runs ----------------
sizes = ["8", "16", "32", "64", "128", "256", "1,024", "65,536"]
run1 = [7.75, 6.54, 7.76, 7.70, 7.22, 7.47, 7.53, 7.78]
run2 = [7.46, 7.50, 7.54, 6.19, 6.21, 7.39, 6.77, 7.47]
fig, ax = plt.subplots(figsize=(8, 4.4), dpi=150); card(fig)
x = range(len(sizes)); w = 0.38
ax.bar([i - w / 2 for i in x], run1, w, label="Run 1", color=TEAL)
ax.bar([i + w / 2 for i in x], run2, w, label="Run 2", color=SLATE)
ax.set_xticks(list(x)); ax.set_xticklabels(sizes)
ax.set_xlabel("Message size (bytes)"); ax.set_ylabel("Throughput (MB/s)"); ax.set_ylim(0, 9.5)
ax.yaxis.grid(True, color=GRID); ax.set_axisbelow(True)
ax.legend(frameon=False, loc="upper right", ncol=2)
ax.set_title("Piccolo-80 CTR throughput on the PC", color=NAVY, fontweight="bold", loc="left")
fig.text(0.01, 0.01, "Dips fall in different places in each run, most likely due to background activity on Windows.", fontsize=7.5, color=SLATE)
fig.tight_layout(rect=(0, 0.04, 1, 1)); fig.savefig("chart4_pc_throughput.png"); plt.close(fig)

# ---------------- Banner ----------------
fig = plt.figure(figsize=(12, 3.6), dpi=150); fig.patch.set_facecolor(NAVY)
ax = fig.add_axes([0, 0, 1, 1]); ax.set_xlim(0, 12); ax.set_ylim(0, 3.6); ax.axis("off")
ax.text(0.5, 2.85, "Piccolo-80 on IoT Devices", color="white", fontsize=30, fontweight="bold", va="center")
ax.text(0.5, 2.25, "Lightweight cipher  ·  Implementation  ·  Benchmark  ·  Secure sensor demo", color=TEAL_L, fontsize=13, va="center")
tiles = [("1,182 bytes", "flash on Arduino Uno (3.7%)", "#2DD4BF"), ("118 bytes", "RAM on Arduino Uno (5.8%)", AMBER), ("PASS", "official test vector on all platforms", "#22C55E")]
for i, (big, small, col) in enumerate(tiles):
    x0 = 0.5 + i * 3.8
    ax.add_patch(FancyBboxPatch((x0, 0.35), 3.5, 1.45, boxstyle="round,pad=0.02,rounding_size=0.12", fc="#16395B", ec=col, lw=2))
    ax.text(x0 + 0.25, 1.28, big, color=col, fontsize=22, fontweight="bold", va="center")
    ax.text(x0 + 0.25, 0.72, small, color="white", fontsize=10.5, va="center")
fig.savefig("banner.png", facecolor=NAVY); plt.close(fig)
print("done")
