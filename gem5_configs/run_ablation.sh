#!/usr/bin/env bash
# 2x2 Factorial Ablation Sweep for Zone 2 Gateway in gem5 SE Mode
# Isolates core count (1 vs 2) from cache capacity (16K/128K vs 32K/256K).
# Run inside the gem5 container/Codespace after cross-compiling the workload:
#   riscv64-linux-gnu-gcc -static -pthread -O2 workloads/irrigation_benchmark_sync.c \
#       -o irrigation_benchmark_sync -lm

set -euo pipefail

GEM5_BIN="${GEM5_BIN:-./build/RISCV/gem5.opt}"
BENCH_BIN="${BENCH_BIN:-./irrigation_benchmark_sync}"
CFG="gem5_configs/smart_irrigation_soc.py"

run_case() {
    local tag="$1"
    local cpus="$2"
    local l1="$3"
    local l2="$4"
    echo "[ABLATION] Running ${tag}: cpus=${cpus}, L1=${l1}, L2=${l2}"
    "${GEM5_BIN}" -d "m5out_${tag}" "${CFG}" \
        --cmd "${BENCH_BIN}" \
        --num-cpus "${cpus}" \
        --l1i_size "${l1}" \
        --l1d_size "${l1}" \
        --l2_size "${l2}"
}

run_case "ablation_1c_16k_128k" 1 "16kB" "128kB"
run_case "ablation_1c_32k_256k" 1 "32kB" "256kB"
run_case "ablation_2c_16k_128k" 2 "16kB" "128kB"
run_case "ablation_2c_32k_256k" 2 "32kB" "256kB"

echo "[ABLATION] Finished all 4 configurations under m5out_ablation_*"
