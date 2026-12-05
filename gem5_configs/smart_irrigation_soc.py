import argparse
import m5
from m5.objects import *

parser = argparse.ArgumentParser(description="Smart Irrigation Multicore SoC Simulation")
parser.add_argument("--cmd", type=str, default="irrigation_benchmark", help="Binary workload to run")
parser.add_argument("--num-cpus", type=int, default=1, help="Number of RISC-V RV64 CPU cores (1 or 2)")
parser.add_argument("--clk-freq", type=str, default="500MHz", help="SoC Clock frequency")
parser.add_argument("--l1d_size", type=str, default="16kB", help="Private L1 Data cache size")
parser.add_argument("--l1i_size", type=str, default="16kB", help="Private L1 Instruction cache size")
parser.add_argument("--l2_size", type=str, default="128kB", help="Shared L2 cache size")
args = parser.parse_args()

print("==================================================================")
print("[gem5] Configuring Smart Irrigation SoC Architecture")
print(f"[gem5] Cores : {args.num_cpus} x RISC-V RV64 @ {args.clk_freq}")
print(f"[gem5] Caches: L1-I={args.l1i_size}, L1-D={args.l1d_size}, L2={args.l2_size}")
print(f"[gem5] Target: {args.cmd}")
print("==================================================================")

system = System()
system.clk_domain = SrcClockDomain(clock=args.clk_freq, voltage_domain=VoltageDomain())
system.mem_mode = 'timing'
system.mem_ranges = [AddrRange('512MB')]

system.cpu = [RiscvTimingSimpleCPU() for _ in range(args.num_cpus)]

class L1_ICache(Cache):
    size = args.l1i_size
    assoc = 2
    tag_latency = 2
    data_latency = 2
    response_latency = 2
    mshrs = 4
    tgts_per_mshr = 20

class L1_DCache(Cache):
    size = args.l1d_size
    assoc = 2
    tag_latency = 2
    data_latency = 2
    response_latency = 2
    mshrs = 4
    tgts_per_mshr = 20

class L2Cache(Cache):
    size = args.l2_size
    assoc = 8
    tag_latency = 10
    data_latency = 10
    response_latency = 10
    mshrs = 16
    tgts_per_mshr = 12

system.l2bus = L2XBar()
system.membus = SystemXBar()

for cpu in system.cpu:
    cpu.icache = L1_ICache()
    cpu.dcache = L1_DCache()
    
    # Direct port connection (gem5 native standard)
    cpu.icache.cpu_side = cpu.icache_port
    cpu.icache.mem_side = system.l2bus.cpu_side_ports
    
    cpu.dcache.cpu_side = cpu.dcache_port
    cpu.dcache.mem_side = system.l2bus.cpu_side_ports
    
    cpu.createInterruptController()

system.l2cache = L2Cache()
system.l2cache.cpu_side = system.l2bus.mem_side_ports
system.l2cache.mem_side = system.membus.cpu_side_ports

system.mem_ctrl = MemCtrl()
system.mem_ctrl.dram = DDR3_1600_8x8()
system.mem_ctrl.dram.range = system.mem_ranges[0]
system.mem_ctrl.port = system.membus.mem_side_ports
system.system_port = system.membus.cpu_side_ports

process = Process()
process.cmd = args.cmd.split()
system.workload = SEWorkload.init_compatible(process.cmd[0])
for cpu in system.cpu:
    cpu.workload = process
    cpu.createThreads()

root = Root(full_system=False, system=system)
m5.instantiate()

print("[gem5] Beginning simulation...")
exit_event = m5.simulate()
print(f"[gem5] Simulation finished at tick {m5.curTick()} because: {exit_event.getCause()}")
print("==================================================================")
