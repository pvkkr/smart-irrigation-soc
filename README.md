# smart-irrigation-soc

gem5 SE (`RiscvTimingSimpleCPU`) configuration, RISC-V C workloads, and telemetry extractors for closed-loop irrigation scheduling across 64 plots.

## Status Note (Preliminary v1 vs. Synchronized v2)

- Reported metrics in Fig. 6 / Table III of the accompanying paper come from the **preliminary archived v1** kernel (`workloads/irrigation_benchmark.c`) and legacy Core 0 parsing (`570,757` vs. `757,541` cycles; `1,152 B -> 0 B` in `system.mem_ctrl.dram.bytesWritten::total`).
- Follow-up synchronized v2 kernel (`workloads/irrigation_benchmark_sync.c`) and the 2x2 factorial sweep (`gem5_configs/run_ablation.sh`) are staged below alongside updated Core 0 + Core 1 + `simInsts` parsers (`compare_compact.py`, `compare_results.py`).

## Files

- `gem5_configs/smart_irrigation_soc.py`: System config for 1-core and 2-core `RiscvTimingSimpleCPU` timing simulation in gem5 SE mode (`500 MHz`, `DDR3_1600_8x8`).
- `gem5_configs/run_ablation.sh`: 2x2 factorial sweep isolating core count (`1` vs. `2`) and cache sizing (`16 KB / 128 KB` vs. `32 KB / 256 KB`).
- `workloads/irrigation_benchmark.c`: Archived v1 C kernel (no inter-thread barrier; Core 1 `<22.0%` rule in source).
- `workloads/irrigation_benchmark_sync.c`: Synchronized v2 C kernel with POSIX cycle barriers and full Eqs. (4)-(8) (`ETc`, `TAW`, `RAW`, `Dr`, `t_irr`, 15/45 cm sensors).
- `compare_compact.py`, `compare_results.py`: Telemetry extractors reporting `Core 0` + `Core 1` cycles/IPC, `simInsts`, L1/L2 miss rates, and `DRAM Bytes Written` (`system.mem_ctrl.dram.bytesWritten::total`). Supports `python3 compare_compact.py --ablation`.
- `results/gem5_baseline_run.json`: Earlier Nov 5, 2025 single-run archive (`570,641` cycles, `102,976 B` reads), distinct from the Fig. 6 paired baseline/proposed printout.

## Build and Run

```bash
riscv64-linux-gnu-gcc -static -pthread -O2 workloads/irrigation_benchmark_sync.c -o irrigation_benchmark_sync -lm
bash gem5_configs/run_ablation.sh
python3 compare_compact.py
python3 compare_compact.py --ablation
```
