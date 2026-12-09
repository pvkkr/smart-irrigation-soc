# smart-irrigation-soc

gem5 Syscall Emulation hardware configuration and RISC-V C workload for closed-loop irrigation scheduling across 64 plots.

## Files

- `gem5_configs/smart_irrigation_soc.py`: System config for single-core and dual-core `RiscvTimingSimpleCPU` simulation in gem5 SE mode (`500 MHz`, `DDR3_1600_8x8`).
- `workloads/irrigation_benchmark.c`: Multi-threaded C kernel evaluating 64 agricultural plots over 10 loops (`float` / `expf()`).
- `compare_compact.py`, `compare_results.py`: Telemetry extractors parsing `m5out_baseline/stats.txt` and `m5out_proposed/stats.txt`.
- `results/gem5_baseline_run.json`: Baseline Plot #0/#1 metadata snapshot.

## Build and Run

```bash
riscv64-linux-gnu-gcc -static -pthread -O2 workloads/irrigation_benchmark.c -o irrigation_benchmark -lm
python3 compare_compact.py
```
