"""Reads results_pc.csv and creates charts (PNG) for the report.
Run:  python plot_results.py
Needs: pip install matplotlib
"""
import csv
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

rows = {}
with open("results_pc.csv", newline="") as f:
    for r in csv.DictReader(f):
        rows[r["metric"]] = (float(r["value"]), r["unit"])

# Chart 1: CTR throughput vs message size
sizes = [8, 16, 32, 64, 128, 256, 1024, 65536]
thr = [rows[f"ctr_{s}_throughput"][0] for s in sizes]
plt.figure(figsize=(7, 4))
plt.bar([str(s) for s in sizes], thr, color="#2b6cb0")
plt.xlabel("Message size (bytes)")
plt.ylabel("Throughput (MB/s)")
plt.title("Piccolo-80 CTR throughput vs message size (PC)")
for i, v in enumerate(thr):
    plt.text(i, v, f"{v:.1f}", ha="center", va="bottom", fontsize=8)
plt.tight_layout()
plt.savefig("chart_throughput.png", dpi=150)
plt.close()

# Chart 2: run-to-run stability of single block time
runs = [rows[f"block_run{i}"][0] for i in range(1, 8)]
plt.figure(figsize=(7, 4))
plt.plot(range(1, 8), runs, marker="o", color="#c05621")
plt.ylim(0, max(runs) * 1.3)
plt.xlabel("Run number")
plt.ylabel("Time per 8-byte block (ns)")
plt.title("Piccolo-80 single block time, 7 runs (PC)")
plt.grid(alpha=0.3)
plt.tight_layout()
plt.savefig("chart_block_runs.png", dpi=150)
plt.close()

print("Created chart_throughput.png and chart_block_runs.png")
