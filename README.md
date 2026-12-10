# smart-irrigation-soc

gem5 SE timing configuration and RISC-V C workloads for closed-loop irrigation scheduling across 64 plots.

## Files

- `gem5_configs/smart_irrigation_soc.py`: System config for single-core and dual-core `RiscvTimingSimpleCPU` timing simulation in gem5 SE mode (`500 MHz`, `DDR3_1600_8x8`).
- `gem5_configs/run_ablation.sh`: 2x2 factorial sweep script isolating core count (`1` vs. `2`) and cache sizing (`16 KB / 128 KB` vs. `32 KB / 256 KB`).
- `workloads/irrigation_benchmark.c`: Archived v1 C kernel reported in the initial 2-scenario gem5 SE run (full FAO-56 `ET0` on Core 0 and streamlined moisture-threshold/NPK loop on Core 1 without an inter-thread barrier).
- `workloads/irrigation_benchmark_sync.c`: Synchronized v2 C kernel adding per-cycle POSIX barriers (eliminating the Core 0 -> Core 1 `et0_water_loss` race) plus full Eqs. (4)-(8) (`ETc`, `TAW`, `RAW`, `Dr`, `t_irr`) and dual-depth moisture fields.
- `compare_compact.py`, `compare_results.py`: Telemetry extractors parsing `m5out_baseline/stats.txt` and `m5out_proposed/stats.txt` (including `system.mem_ctrl.dram.bytesWritten::total`).
- `results/gem5_baseline_run.json`: Earlier Plot #0/#1 metadata snapshot.

## Build and Run

```bash
riscv64-linux-gnu-gcc -static -pthread -O2 workloads/irrigation_benchmark_sync.c -o irrigation_benchmark_sync -lm
bash gem5_configs/run_ablation.sh
python3 compare_compact.py
```
