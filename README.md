<!--- Copyright SwizzleFFT authors. -->
<!--- SPDX-License-Identifier: MIT  -->

SwizzleFFT: Reusable HLS Memory Partitioning for Butterfly Transforms
==============================================================================

[**Documentation**](docs/README.md) | [**Getting Started**](docs/getting_started.md) | [**API Reference**](docs/api.md) | [**Examples**](examples) | [**Paper Artifact**](artifact/README.md)

[![License](https://img.shields.io/badge/license-MIT-blue)](LICENSE)
![Test](https://github.com/cornell-zhang/swizzle-fft/actions/workflows/test.yml/badge.svg)

SwizzleFFT is a header-only HLS C++ library of memory-partitioned buffers and pipelines for butterfly transforms. A stage of a parallel FFT writes consecutive samples and reads samples that are one stride apart. No cyclic or block partition serves both without conflicts. SwizzleFFT stores the data in **XOR-swizzled linear layouts** that do, and turns the layout into banks, lane swaps, and addresses that Vitis HLS schedules at II = 1. It offers several key features:
* **Conflict-Free by Construction**: Layouts are bank maps over F<sub>2</sub>. Every buffer checks its write and read patterns with a rank test at compile time, so a conflicting configuration does not compile.
* **Reusable Building Blocks**: Stage buffers, streaming transpositions, and bit-reversal reorders are templates over the element type, the number of lanes, and the stride. They work in your own loops as well as in the complete pipelines.
* **One Pipeline, Several Transforms**: Butterfly policies plug FFT (complex FP32), fast Hadamard transform (FP32), and negacyclic NTT (primes *k* 2<sup>*m*</sup> + 1 below 2<sup>32</sup> with *k* < 2<sup>*m*</sup>) into the same banked and streaming pipelines, in radix 2, 4, and 8 for the FFT.
* **Full Throughput**: The pipelines accept *W* samples in every cycle, for transforms of *N* points one result every *N/W* cycles without gaps between transforms.


## Getting Started

The library has no dependencies besides a C++14 compiler for functional simulation and Vitis HLS (tested with 2023.2) for synthesis.

```bash
git clone https://github.com/cornell-zhang/swizzle-fft.git
cd swizzle-fft
make -j8 test       # functional checks of all kernels, about a minute, no Vitis needed
```

A complete kernel is a few lines. This one computes 1,024-point FFTs on 16 samples per cycle, in natural order at both ends:

```cpp
#include "swizzle/butterfly.h"
#include "swizzle/pipeline_banked.h"
#include "swizzle/reorder.h"

using Beat = swizzle::Beat<swizzle::cfloat, 16>;       // 16 complex samples per cycle

void fft1024(hls::stream<Beat>& in, hls::stream<Beat>& out) {
#pragma HLS dataflow
  hls::stream<Beat> reversed;
#pragma HLS stream variable=reversed depth=8
  // log2(N) = 10, log2(W) = 4, 32 transforms per call
  swizzle::banked_pipeline<swizzle::Fft, 10, 4, 32>(in, reversed);
  swizzle::bitrev_reorder<swizzle::cfloat, 10, 4, swizzle::IdentityOrder, 32 * 64>(reversed, out);
}
```

The kernels in [`kernels/`](kernels) wrap all pipelines behind stream interfaces. To synthesize one:

```bash
KERNEL=fft_stream LOG2N=10 LOG2W=4 NATURAL=1 COSIM=1 vitis_hls -f scripts/run_hls.tcl
```

To change the radix, set `RADIX=4` or `RADIX=8` for a kernel, or pass a plan to the pipeline in C++: `swizzle::Radix<4>`, or one radix per stage as in `swizzle::Stages<8, 8, 4, 4>`. The [radix guide](docs/radix.md) shows both and lists what each transform supports.

Please see the [documentation](docs/README.md) for the interfaces, all options, and how to use the buffers in your own design. If you encounter any problems, please feel free to open an [issue](https://github.com/cornell-zhang/swizzle-fft/issues).

### Repository Layout

| Path | Contents |
| --- | --- |
| [`include/swizzle/`](include/swizzle) | The library |
| [`kernels/`](kernels) | Top-level FFT, FHT, and NTT kernels |
| [`examples/`](examples) | A stage buffer in a custom loop, a complete FFT, one FFT with several radix plans |
| [`tests/`](tests) | Functional checks against reference models |
| [`scripts/run_hls.tcl`](scripts/run_hls.tcl) | Vitis HLS flow for the kernels |
| [`docs/`](docs) | Documentation |
| [`artifact/`](artifact) | Reproduction of every table and figure of the paper |


## Performance

Placed and routed on an AMD Alveo U280 with Vitis HLS and Vivado 2023.2, for complex FP32 FFTs with natural-order inputs and outputs:

| Design | N | W | Throughput (GSa/s) | Latency (us) | LUT | DSP | BRAM |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `fft_stream` | 256 | 16 | 4.84 | 0.64 | 156,347 | 474 | 0 |
| `fft_stream` | 1,024 | 16 | 4.74 | 1.36 | 203,802 | 666 | 61 |
| `fft_stream` | 1,024 | 32 | 8.48 | 1.09 | 398,110 | 1,314 | 0 |
| `fft_banked` | 1,024 | 32 | 9.10 | 1.43 | 444,763 | 1,536 | 0 |

The [artifact](artifact/README.md) has the scripts and the data for all designs of the paper, including the comparisons with HP-FFT, Spiral, FlexLLM, and StreamNTT.


## Publication
Please refer to our [FPGA'27 paper](https://doi.org/10.1145/3831584.3874736) for more details. If you use SwizzleFFT in your research, please cite our paper:
> Hongzheng Chen, Niansong Zhang, and Zhiru Zhang, "**SwizzleFFT: Reusable HLS Memory-Partitioning Library for Butterfly Transforms with Linear Layouts**", *International Symposium on Field-Programmable Gate Arrays (FPGA)*, 2027.

```bibtex
@inproceedings{chen2027swizzlefft,
  title     = {{SwizzleFFT}: Reusable {HLS} Memory-Partitioning Library for Butterfly Transforms with Linear Layouts},
  author    = {Chen, Hongzheng and Zhang, Niansong and Zhang, Zhiru},
  booktitle = {Proceedings of the 2027 ACM/SIGDA International Symposium on Field Programmable Gate Arrays (FPGA '27)},
  year      = {2027},
  doi       = {10.1145/3831584.3874736}
}
```


## Related Projects
* FFT Generators: [HP-FFT](https://github.com/UCLA-VAST/HP-FFT-HLS), [Spiral](https://www.spiral.net)
* Hadamard and Number-Theoretic Transforms: [FlexLLM](https://github.com/Crazy-James26/FlexLLM), [StreamNTT](https://github.com/applesforme/StreamNTT)
* Accelerator Design: [Allo](https://github.com/cornell-zhang/allo)
