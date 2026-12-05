# Smart Irrigation SoC — gem5 RISC-V Microarchitecture & Telemetry Suite

Cycle-accurate gem5 Syscall Emulation (SE) configuration, statically compiled RISC-V C workload, and `stats.txt` telemetry extraction scripts for the study:

> **Dual-Core RISC-V Microarchitecture and Coherent Cache Hierarchy for a 500-Acre Smart Irrigation System: A gem5 Simulation Study**  
> P. Venkata Kishor Kumar Reddy, C. S. Preetham Reddy, and Srikanth Annamareddy  
> Department of Electronics and Communication Engineering, Koneru Lakshmaiah Educational Foundation (KLEF), Vaddeswaram, Andhra Pradesh, India

---

## Repository Contents

- `gem5_configs/smart_irrigation_soc.py` — Cycle-accurate gem5 SE simulation script configuring Baseline (Scenario 1: single `RiscvTimingSimpleCPU` @ 500 MHz, 16 KB private L1-I/D, 128 KB shared L2, `DDR3_1600_8x8`) and Proposed SoC (Scenario 2: dual `RiscvTimingSimpleCPU` @ 500 MHz, 32 KB private L1-I/D, `L2XBar` snooping coherence, 256 KB shared L2, `DDR3_1600_8x8`). Only Zone 2 (central compute gateway) was simulated in gem5; Zones 1 and 3 are analytical datasheet designs.
- `workloads/irrigation_benchmark.c` — POSIX multi-threaded C kernel processing 64 agricultural plots over 10 closed-loop cycles (FAO-56 Penman-Monteith $ET_0$ with $G = 0.2\ \text{MJ}/(\text{m}^2\cdot\text{day})$, moisture deficit scheduling, NPK dosing, and latching solenoid pulse duration).
- `compare_compact.py` — Parser that extracts core cycle counts, IPC, L1-I/D and L2 miss/hit rates, and DRAM read/writeback volume directly from `m5out_baseline/stats.txt` and `m5out_proposed/stats.txt`.
- `compare_results.py` — Extended telemetry comparison helper for `m5out_baseline/stats.txt` and `m5out_proposed/stats.txt`.
- `results/gem5_baseline_run.json` — Archived baseline metadata and Plot #0/#1 agronomic output snapshot.

---

## Reproducing the gem5 Simulation & `stats.txt` Outputs

1. **Cross-compile the static RISC-V 64-bit binary** inside your gem5 build environment:
   ```bash
   riscv64-linux-gnu-gcc -static -pthread -O2 workloads/irrigation_benchmark.c -o irrigation_benchmark -lm
   ```
2. **Run Scenario 1 (Baseline) and Scenario 2 (Proposed Dual-Core SoC)** in gem5 SE mode to generate `m5out_baseline/stats.txt` and `m5out_proposed/stats.txt`.
3. **Extract and compare telemetry counters**:
   ```bash
   python3 compare_compact.py
   ```
