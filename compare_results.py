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
    cycles  = get_val(r"system\.cpu0?\.numCycles\s+([0-9]+)")
    ipc     = get_val(r"system\.cpu0?\.ipc\s+([0-9\.]+)")
    dmiss   = float(get_val(r"system\.cpu0?\.dcache\.overallMissRate::total\s+([0-9\.]+)", "0")) * 100
    imiss   = float(get_val(r"system\.cpu0?\.icache\.overallMissRate::total\s+([0-9\.]+)", "0")) * 100
    l2miss  = float(get_val(r"system\.l2cache\.overallMissRate::total\s+([0-9\.]+)", "0")) * 100
    l2_m    = get_val(r"system\.l2cache\.overallMisses::total\s+([0-9]+)")
    l2_h    = get_val(r"system\.l2cache\.overallHits::total\s+([0-9]+)")
    d_read  = get_val(r"system\.mem_ctrl\.dram\.bytesRead::total\s+([0-9]+)")
    d_write = get_val(r"system\.mem_ctrl\.dram\.bytesWritten::total\s+([0-9]+)")

    return {
        "time": f"{sim_sec:.6f}",
        "ticks": ticks,
        "cycles": cycles,
        "ipc": ipc,
        "dmiss": f"{dmiss:.2f}%",
        "imiss": f"{imiss:.2f}%",
        "l2miss": f"{l2miss:.2f}%",
        "l2_m": l2_m,
        "l2_h": l2_h,
        "dram_read": d_read,
        "dram_write": d_write
    }

b = get_stats("m5out_baseline/stats.txt")
p = get_stats("m5out_proposed/stats.txt")

if not b or not p:
    print("[ERROR] Could not find stats files. Please make sure m5out_baseline/stats.txt and m5out_proposed/stats.txt exist.")
else:
    print("=" * 78)
    print("   GEM5 HARDWARE SIMULATION TELEMETRY: SCENARIO 1 vs SCENARIO 2")
    print("=" * 78)
    print("{:<32} | {:<20} | {:<20}".format("Metric", "Scenario 1 Baseline", "Scenario 2 Proposed"))
    print("-" * 78)
    print("{:<32} | {:<20} | {:<20}".format("Execution Time (seconds)", b["time"], p["time"]))
    print("{:<32} | {:<20} | {:<20}".format("Total Silicon Ticks", b["ticks"], p["ticks"]))
    print("{:<32} | {:<20} | {:<20}".format("Total CPU Cycles Elapsed", b["cycles"], p["cycles"]))
    print("{:<32} | {:<20} | {:<20}".format("Core 0 IPC (Throughput)", b["ipc"], p["ipc"]))
    print("-" * 78)
    print("{:<32} | {:<20} | {:<20}".format("L1 Data Cache Miss Rate", b["dmiss"], p["dmiss"]))
    print("{:<32} | {:<20} | {:<20}".format("L1 Instruction Miss Rate", b["imiss"], p["imiss"]))
    print("{:<32} | {:<20} | {:<20}".format("Shared L2 Cache Miss Rate", b["l2miss"], p["l2miss"]))
    print("{:<32} | {:<20} | {:<20}".format("Shared L2 Total Misses", b["l2_m"], p["l2_m"]))
    print("{:<32} | {:<20} | {:<20}".format("Shared L2 Total Hits", b["l2_h"], p["l2_h"]))
    print("-" * 78)
    print("{:<32} | {:<20} | {:<20}".format("DRAM Memory Read (Bytes)", b["dram_read"], p["dram_read"]))
    print("{:<32} | {:<20} | {:<20}".format("DRAM Memory Written (Bytes)", b["dram_write"], p["dram_write"]))
    print("=" * 78)
