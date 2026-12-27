# SwizzleFFT Artifact

This folder reproduces every table and figure of the FPGA 2027 paper [SwizzleFFT: Reusable HLS Memory-Partitioning Library for Butterfly Transforms with Linear Layouts](https://doi.org/10.1145/3831584.3874736). If you want to use the library in your own designs, please start from the [main README](../README.md) and the [documentation](../docs/README.md) instead.

Each table and figure has its own subfolder with a README, a script `run.sh` that runs everything from HLS to place and route, a script `report.py` that prints the table or draws the plot, and the measurements behind the paper (`paper.csv`).

| Item | Content | Needs | Tool time | Folder |
| --- | --- | --- | ---: | --- |
| Figure 1 | Bank assignments, cyclic vs. swizzled | C++ compiler | seconds | [`figure1`](figure1) |
| Theorem 1 | Minimum-cost bank map | Python | seconds | [`theorem1`](theorem1) |
| Listing 1 | Stage buffer and its caller | C++ compiler, optionally Vitis | seconds | [`listing1`](listing1) |
| Figure 2 | Pipeline structure, transposition | C++ compiler | seconds | [`figure2`](figure2) |
| Table 1 | FFT and FHT at W = 32 | Vitis | 15 h | [`table1`](table1) |
| Figure 3 | FFT, all sizes and widths | Vitis | 77 h | [`figure3`](figure3) |
| Table 2 | NTT vs. StreamNTT | Vitis, TAPA | 4 h | [`table2`](table2) |
| Table 3 | Radix-4/8 FFT vs. Spiral | Vitis | 14 h | [`table3`](table3) |
| Table 4 | Ablation at W = 64 | Vitis | 34 h | [`table4`](table4) |
| Figure 4 | FHT vs. FlexLLM | Vitis | 14 h | [`figure4`](figure4) |

Tool time is the sum over all design points when they run one after another. The points are independent, so with `-j` they run in parallel. All 93 points together take about 130 hours of tool time, or one night with 24 jobs. Points that several items share run once.

There are three ways to check a result, from quick to complete:
1. **From the paper data (seconds, no Vitis):** `python3 table1/report.py --data paper` recomputes the table and the numbers quoted in the text from the raw measurements in `paper.csv`.
2. **RTL only (hours):** `sh table1/run.sh --steps rtl` generates the RTL, checks its outputs in RTL simulation, and measures latency and interval in cycles.
3. **Complete (see the table):** `sh table1/run.sh` also places and routes every design for the clock frequency and the resources.


## Clone the Repository

```bash
git clone https://github.com/cornell-zhang/swizzle-fft.git
cd swizzle-fft
```

All commands below start from this directory.


## Setup Environment (Est. Time: 10 mins, plus Vitis)

### Vitis Toolchain

The experiments need **Vitis HLS and Vivado 2023.2** on Linux with support for the Alveo U280 (part `xcu280-fsvh2892-2L-e`). Other versions generate different RTL. The tools are available from the [AMD website](https://www.xilinx.com/support/download/index.html/content/xilinx/en/downloadNav/vitis/2023-2.html). Source the settings script so that `vitis_hls`, `vivado`, and `xsim` are in `PATH`:

```bash
source /path/to/Xilinx/Vitis/2023.2/settings64.sh
which vitis_hls vivado xsim
```

### Python

The scripts need Python 3.6 or later and no packages, except for the plots (matplotlib) and the StreamNTT generator (numpy, sympy):

```bash
pip install -r artifact/requirements.txt
```

### Baseline Systems

The baselines are not part of this repository, because their licenses do not allow or do not mention redistribution. This script fetches them at the versions of the paper:

```bash
sh artifact/baselines/fetch.sh
```

> [!NOTE]
> The Spiral cores come from an online generator that is not always reachable. If it does not answer, run the script again later. All other experiments work without it. See [`baselines/README.md`](baselines/README.md) for this and for the changes we make to HP-FFT.

StreamNTT (the four baseline rows of Table 2) also needs the [TAPA](https://github.com/tuna/tapa) compiler in `PATH` ([installation guide](https://tapa.readthedocs.io/en/main/start/installation.html)).

> [!NOTE]
> We used TAPA 0.1.20250127, which is no longer among the [public releases](https://github.com/tuna/tapa/releases) as of December 2026. We have not tested newer versions, which may need changes to the `tapa` commands in [`scripts/flows.py`](scripts/flows.py) and may generate different RTL. Our own NTT designs do not need TAPA.

### Machine

Place and route needs up to 35 GB of memory per design at W = 64, 19 GB at W = 32, and 14 GB below that. The driver starts a design only when its estimated peak fits into the free memory. Each finished design leaves up to 1.2 GB of files. Reserve about 40 GB for all points.


## Kick-the-Tires (Est. Time: 15 mins)

First run all checks that need no Vitis. They cover Figure 1, Figure 2, Listing 1, and Theorem 1, simulate the designs of the ablation study, and regenerate all tables and plots from the paper data. This takes about a minute:

```bash
make -j8 test          # the library and its kernels
make -j8 artifact      # the artifact
```

The outputs end with `all functional checks passed` and `all artifact checks passed`.

Then run one small design through the complete flow:

```bash
python3 artifact/scripts/run.py ntt-stream-n1024-q3221225473-w8
```

After about 15 minutes, you are expected to see these lines, up to the times:

```
[   0.0 min] 1 points in .../artifact/work, 1 at a time
[   0.0 min] ntt-stream-n1024-q3221225473-w8      rtl started
[   1.7 min] ntt-stream-n1024-q3221225473-w8      rtl done: latency 577, interval 128 cycles, function pass
[   1.7 min] ntt-stream-n1024-q3221225473-w8      pnr started
[  16.4 min] ntt-stream-n1024-q3221225473-w8      pnr done: 344.8 MHz, 20319 LUT, 30141 FF, 160 DSP, 17 BRAM18
[  16.4 min] 1 points finished, 0 failed
```

This is the last "Streaming" row of Table 2: 577 cycles of latency, an interval of 128 cycles, and 160 DSPs.


## Reproduce Experiments

Every experiment works the same way. For Table 1:

```bash
sh artifact/table1/run.sh -j 8                    # run all designs, then print the report
python3 artifact/table1/report.py                 # print the report again
python3 artifact/table1/report.py --data paper    # the same report from the paper data
```

We recommend `tmux` for the long runs. The command can be interrupted and repeated: finished steps are skipped and failed ones run again. To run everything at once:

```bash
python3 artifact/scripts/run.py -j 16 all
make -C artifact reports DATA=work
```

A report has up to three parts: the table as in the paper, the numbers that the text of the paper quotes next to the numbers from your runs, and the differences to the paper for every design point. It is printed and written to `out/report.md` in the folder of the item, together with the plot of a figure.

### Outputs

Results go to `artifact/work/<point>/`, or to `$ARTIFACT_WORK/<point>/` if this variable is set:

| File | Content |
| --- | --- |
| `rtl.json` | latency, interval, largest loop II, result of the functional check |
| `pnr.json` | clock, slack, LUT, FF, DSP, BRAM, nets with routing errors |
| `hls/`, `tapa/`, `rtl/`, `sim/` | the HLS project or RTL and its simulation |
| `pnr/` | scripts, logs, and reports of Vivado |

`python3 artifact/scripts/run.py --list` shows all points, their state, and the items that use them. Single points and patterns also work as targets, for example `run.py 'fft-stream-n256-*'`.

### What the flow measures

* **Function.** The RTL simulation checks every output against a reference model. A design with wrong outputs fails.
* **Latency *L*** is the number of cycles from the first input beat to the last output beat of the first transform. **Interval *I*** (II in the tables) is the average number of cycles between the ends of consecutive transforms, over the last three quarters of a back-to-back stream. Both are read from the handshake signals in the RTL waveform, not from HLS reports.
* **Clock and resources** come from out-of-context synthesis, placement, and routing in Vivado with a target of 3.333 ns: *f* = 1 / (3.333 ns - worst slack). BRAM counts blocks of 18 Kbit.
* **Throughput** is *N f / I* samples/s, or *f / I* transforms/s for the NTT. **Latency in time** is *L / f*.

### Expected Variation

Your results do not have to be bit-identical to the paper. We [reran all points](verification) with the code of this repository. This is what to expect with the same tool versions:

* **Function, latency, interval, and DSP** should match the paper exactly.
* **BRAM** should match exactly. Two HP-FFT baselines in our rerun differed slightly: `hpfft-n1024-w8` used 275 instead of 277 blocks and `hpfft-n1024-w16` used 408 instead of 404.
* **LUT and FF** were within 0.2% of the paper in our rerun. The reports accept 1%.
* **The clock** varies the most. In our rerun it was between 7.9% lower and 12.6% higher, with a median difference of 0.3%. The reports accept 15%. Vitis HLS can number the generated modules and signals differently from run to run, and this can lead to a different placement of the same circuit. Throughput and latency in time change with the clock.
* **The order of two designs** can change when their clocks are close. Streaming and banked designs of the same size have the same interval, so the one with the higher clock has the higher throughput, and in our rerun this was the other one in 9 of 19 cases. The [verification page](verification) lists them. The advantage over HP-FFT, FlexLLM, and StreamNTT never changed sides.

Every report ends with a table of the differences to the paper.


## Further Usage

* To collect your results in one file, use `python3 artifact/scripts/collect.py results.csv`. Every report accepts it as `--data results.csv`.
* To try other sizes or options, add a point to [`scripts/points.py`](scripts/points.py). The [kernel documentation](../docs/kernels.md) lists the options.
* [`scripts/flows.py`](scripts/flows.py) has the complete flow of every design in one file.


## More Information

Please open an [issue](https://github.com/cornell-zhang/swizzle-fft/issues) for any questions.
