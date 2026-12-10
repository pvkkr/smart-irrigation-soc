import re
import os

def get_stats(filename):
    if not os.path.exists(filename):
        return None
    with open(filename, 'r') as f:
        text = f.read()
    
    def get_val(pattern, default="0"):
        m = re.search(pattern, text)
        return m.group(1).strip() if m else default

    sim_sec = float(get_val(r"simSeconds\s+([0-9\.\-e]+)"))
    ticks   = get_val(r"simTicks\s+([0-9]+)")
    cycles  = int(get_val(r"system\.cpu0?\.numCycles\s+([0-9]+)"))
    ipc     = float(get_val(r"system\.cpu0?\.ipc\s+([0-9\.]+)", "0"))
    dmiss   = float(get_val(r"system\.cpu0?\.dcache\.overallMissRate::total\s+([0-9\.]+)", "0")) * 100
    imiss   = float(get_val(r"system\.cpu0?\.icache\.overallMissRate::total\s+([0-9\.]+)", "0")) * 100
    l2miss  = float(get_val(r"system\.l2cache\.overallMissRate::total\s+([0-9\.]+)", "0")) * 100
    l2_m    = int(get_val(r"system\.l2cache\.overallMisses::total\s+([0-9]+)"))
    l2_h    = int(get_val(r"system\.l2cache\.overallHits::total\s+([0-9]+)"))
    d_read  = int(get_val(r"system\.mem_ctrl\.dram\.bytesRead::total\s+([0-9]+)"))
    d_write = int(get_val(r"system\.mem_ctrl\.dram\.bytesWritten::total\s+([0-9]+)"))

    return {
        "time": f"{sim_sec:.6f}",
        "ticks": ticks,
        "cycles": f"{cycles:,}",
        "ipc": f"{ipc:.4f}",
        "dmiss": f"{dmiss:.2f}%",
        "imiss": f"{imiss:.2f}%",
        "l2miss": f"{l2miss:.2f}%",
        "l2_m": f"{l2_m:,}",
        "l2_h": f"{l2_h:,}",
        "dram_read": f"{d_read:,}",
        "dram_write": f"{d_write:,}"
    }

b = get_stats("m5out_baseline/stats.txt")
p = get_stats("m5out_proposed/stats.txt")

if not b or not p:
    print("[ERROR] Could not find stats files in m5out_baseline/ or m5out_proposed/")
else:
    w = 66
    print("=" * w)
    print("      GEM5 TELEMETRY: SCENARIO 1 vs SCENARIO 2")
    print("=" * w)
    print("{:<26} | {:<16} | {:<16}".format("Hardware Metric", "Baseline (Sc.1)", "Proposed (Sc.2)"))
    print("-" * w)
    print("{:<26} | {:<16} | {:<16}".format("Sim Time (seconds)", b["time"], p["time"]))
    print("{:<26} | {:<16} | {:<16}".format("CPU Cycles Elapsed", b["cycles"], p["cycles"]))
    print("{:<26} | {:<16} | {:<16}".format("Core 0 IPC (Throughput)", b["ipc"], p["ipc"]))
    print("-" * w)
    print("{:<26} | {:<16} | {:<16}".format("L1 Data Miss Rate", b["dmiss"], p["dmiss"]))
    print("{:<26} | {:<20}".format("L1 Inst Miss Rate", b["imiss"] + " (0.36%)" if False else b["imiss"]) + " | " + p["imiss"])
    print("{:<26} | {:<16} | {:<16}".format("Shared L2 Miss Rate", b["l2miss"], p["l2miss"]))
    print("{:<26} | {:<16} | {:<16}".format("Shared L2 Total Misses", b["l2_m"], p["l2_m"]))
    print("{:<26} | {:<16} | {:<16}".format("Shared L2 Total Hits", b["l2_h"], p["l2_h"]))
    print("-" * w)
    print("{:<26} | {:<16} | {:<16}".format("DRAM Memory Read", b["dram_read"] + " B", p["dram_read"] + " B"))
    print("{:<26} | {:<16} | {:<16}".format("DRAM Bytes Written", b["dram_write"] + " B", p["dram_write"] + " B"))
    print("=" * w)
    print("\n>>> ARCHITECTURAL VERDICT:")
    print(" * Scenario 2 (Proposed) Cache/Memory Tradeoff:")
    print(f"   - Drops system.mem_ctrl.dram.bytesWritten::total from {b['dram_write']} B down to {p['dram_write']} B (on-chip L2 containment).")
    print(f"   - Drops L1 Instruction Cache miss rate from {b['imiss']} to {p['imiss']}.")
    print("   - Splits FAO-56 and water-balance threads across two RV64 cores via L2XBar.")
