# Getting Started

## Requirements

* A C++14 compiler (tested with GCC and Clang) and GNU make for the functional checks. No Vitis is needed: [`tests/sim/`](../tests/sim) holds small stand-ins for `hls_stream.h` and `ap_int.h`.
* Vitis HLS for synthesis. The paper and all numbers in this repository use version 2023.2. The kernels are plain HLS C++ with standard pragmas.

The library is header-only. To use it in a project, add `include/` to the compiler's include path.

## Run the functional checks

```bash
make -j8 test
```

This compiles every kernel for a range of transform sizes and lanes, runs two calls of each, and compares the outputs with a reference model. It takes about a minute. The last line is

```
all functional checks passed
```

Single groups are targets of [`tests/Makefile`](../tests/Makefile), for example `make -C tests -j8 fft-stream`.

## Synthesize a kernel

Source the settings script of Vitis, then select the kernel and its size with environment variables:

```bash
source /path/to/Vitis_HLS/2023.2/settings64.sh
KERNEL=fft_stream LOG2N=8 LOG2W=3 NATURAL=1 COSIM=1 vitis_hls -f scripts/run_hls.tcl
```

The flow runs C simulation, synthesis, and, with `COSIM=1`, RTL cosimulation with the same testbench. The project is written to `prj_fft_stream_n8_w3`:

* `sol1/syn/report/csynth.rpt`: every loop of the pipeline reaches II = 1.
* `sol1/syn/verilog`: the generated RTL.
* `sol1/sim/report`: the cosimulation result.

[Kernels](kernels.md) lists all options. The defaults target the Alveo U280 at 300 MHz (`PART`, `CLOCK`).

## Place and route

The artifact scripts run synthesis, cosimulation, and out-of-context place and route for any design point of the paper and collect latency, interval, clock, and resources:

```bash
python3 artifact/scripts/run.py fft-stream-n256-w8
cat artifact/work/fft-stream-n256-w8/pnr.json
```

`python3 artifact/scripts/run.py --list` shows the available points.
