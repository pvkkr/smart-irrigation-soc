import re
import os
import sys


def get_stats(filename):
    if not os.path.exists(filename):
        return None
    with open(filename, "r", encoding="utf-8", errors="ignore") as f:
        text = f.read()

    def get_val(pattern, default=None):
        m = re.search(pattern, text)
        return m.group(1).strip() if m else default

    sim_sec = float(get_val(r"simSeconds\s+([0-9\.\-e]+)", "0"))
    ticks = get_val(r"simTicks\s+([0-9]+)", "0")
    sim_insts = int(get_val(r"simInsts\s+([0-9]+)", "0"))

    c0_cycles = int(get_val(r"system\.cpu0?\.numCycles\s+([0-9]+)", "0"))
    c0_ipc = float(get_val(r"system\.cpu0?\.ipc\s+([0-9\.]+)", "0"))
    c0_insts = int(get_val(r"system\.cpu0?\.commitStats0\.numInsts\s+([0-9]+)", get_val(r"system\.cpu0?\.committedInsts\s+([0-9]+)", "0")))

    c1_cycles_raw = get_val(r"system\.cpu1\.numCycles\s+([0-9]+)")
    c1_ipc_raw = get_val(r"system\.cpu1\.ipc\s+([0-9\.]+)")
    c1_insts_raw = get_val(r"system\.cpu1\.commitStats0\.numInsts\s+([0-9]+)", get_val(r"system\.cpu1\.committedInsts\s+([0-9]+)"))

    dmiss = float(get_val(r"system\.cpu0?\.dcache\.overallMissRate::total\s+([0-9\.]+)", "0")) * 100
    imiss = float(get_val(r"system\.cpu0?\.icache\.overallMissRate::total\s+([0-9\.]+)", "0")) * 100
    l2miss = float(get_val(r"system\.l2cache\.overallMissRate::total\s+([0-9\.]+)", "0")) * 100
    l2_m = int(get_val(r"system\.l2cache\.overallMisses::total\s+([0-9]+)", "0"))
    l2_h = int(get_val(r"system\.l2cache\.overallHits::total\s+([0-9]+)", "0"))
    d_read = int(get_val(r"system\.mem_ctrl\.dram\.bytesRead::total\s+([0-9]+)", "0"))
    d_write = int(get_val(r"system\.mem_ctrl\.dram\.bytesWritten::total\s+([0-9]+)", "0"))

    total_ipc = c0_ipc + (float(c1_ipc_raw) if c1_ipc_raw is not None else 0.0)

    return {
        "time": f"{sim_sec:.6f}",
        "ticks": ticks,
        "sim_insts": f"{sim_insts:,}" if sim_insts else "N/A",
        "c0_cycles": f"{c0_cycles:,}",
        "c0_ipc": f"{c0_ipc:.4f}",
        "c0_insts": f"{c0_insts:,}" if c0_insts else "N/A",
        "c1_cycles": f"{int(c1_cycles_raw):,}" if c1_cycles_raw is not None else "N/A (1-core)",
        "c1_ipc": f"{float(c1_ipc_raw):.4f}" if c1_ipc_raw is not None else "N/A (1-core)",
        "c1_insts": f"{int(c1_insts_raw):,}" if c1_insts_raw is not None else "N/A (1-core)",
        "total_ipc": f"{total_ipc:.4f}",
        "dmiss": f"{dmiss:.2f}%",
        "imiss": f"{imiss:.2f}%",
        "l2miss": f"{l2miss:.2f}%",
        "l2_m": f"{l2_m:,}",
        "l2_h": f"{l2_h:,}",
        "dram_read": f"{d_read:,}",
        "dram_write": f"{d_write:,}",
    }


def print_pair(b_dir="m5out_baseline", p_dir="m5out_proposed"):
    b = get_stats(os.path.join(b_dir, "stats.txt"))
    p = get_stats(os.path.join(p_dir, "stats.txt"))
    if not b or not p:
        print(f"[ERROR] Could not find stats files in {b_dir}/ or {p_dir}/")
        return

    w = 70
    print("=" * w)
    print("      GEM5 TELEMETRY: SCENARIO 1 vs SCENARIO 2")
    print("=" * w)
    print(f"{'Hardware Metric':<30} | {'Baseline (Sc.1)':<16} | {'Proposed (Sc.2)':<16}")
    print("-" * w)
    print(f"{'Sim Time (seconds)':<30} | {b['time']:<16} | {p['time']:<16}")
    print(f"{'Total Sim Insts':<30} | {b['sim_insts']:<16} | {p['sim_insts']:<16}")
    print(f"{'Core 0 Cycles Elapsed':<30} | {b['c0_cycles']:<16} | {p['c0_cycles']:<16}")
    print(f"{'Core 0 IPC':<30} | {b['c0_ipc']:<16} | {p['c0_ipc']:<16}")
    print(f"{'Core 1 Cycles Elapsed':<30} | {b['c1_cycles']:<16} | {p['c1_cycles']:<16}")
    print(f"{'Core 1 IPC':<30} | {b['c1_ipc']:<16} | {p['c1_ipc']:<16}")
    print(f"{'Aggregate Core IPC':<30} | {b['total_ipc']:<16} | {p['total_ipc']:<16}")
    print("-" * w)
    print(f"{'L1 Data Miss Rate':<30} | {b['dmiss']:<16} | {p['dmiss']:<16}")
    print(f"{'L1 Inst Miss Rate':<30} | {b['imiss']:<16} | {p['imiss']:<16}")
    print(f"{'Shared L2 Miss Rate':<30} | {b['l2miss']:<16} | {p['l2miss']:<16}")
    print(f"{'Shared L2 Total Misses':<30} | {b['l2_m']:<16} | {p['l2_m']:<16}")
    print(f"{'Shared L2 Total Hits':<30} | {b['l2_h']:<16} | {p['l2_h']:<16}")
    print("-" * w)
    print(f"{'DRAM Bytes Read':<30} | {b['dram_read'] + ' B':<16} | {p['dram_read'] + ' B':<16}")
    print(f"{'DRAM Bytes Written':<30} | {b['dram_write'] + ' B':<16} | {p['dram_write'] + ' B':<16}")
    print("=" * w)


def print_ablation():
    tags = [
        ("1c_16k_128k", "m5out_ablation_1c_16k_128k"),
        ("1c_32k_256k", "m5out_ablation_1c_32k_256k"),
        ("2c_16k_128k", "m5out_ablation_2c_16k_128k"),
        ("2c_32k_256k", "m5out_ablation_2c_32k_256k"),
    ]
    rows = [(label, get_stats(os.path.join(d, "stats.txt"))) for label, d in tags]
    if all(s is None for _, s in rows):
        print("[ERROR] No m5out_ablation_*/stats.txt directories found.")
        return
    print("=" * 98)
    print("   2x2 FACTORIAL ABLATION TELEMETRY (irrigation_benchmark_sync)")
    print("=" * 98)
    print(f"{'Config':<14} | {'SimTime':<10} | {'SimInsts':<10} | {'C0 IPC':<8} | {'C1 IPC':<12} | {'L1-I':<7} | {'DRAM Read':<11} | {'DRAM Written'}")
    print("-" * 98)
    for label, s in rows:
        if not s:
            print(f"{label:<14} | MISSING")
            continue
        print(f"{label:<14} | {s['time']:<10} | {s['sim_insts']:<10} | {s['c0_ipc']:<8} | {s['c1_ipc']:<12} | {s['imiss']:<7} | {s['dram_read'] + ' B':<11} | {s['dram_write']} B")
    print("=" * 98)


if __name__ == "__main__":
    if "--ablation" in sys.argv:
        print_ablation()
    else:
        print_pair()
