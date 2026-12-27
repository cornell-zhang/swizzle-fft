# Baseline Systems

`sh fetch.sh` downloads all baselines into the `upstream/` folders. Nothing from them is part of this repository.

| Baseline | Used in | Version | Why it is not included |
| --- | --- | --- | --- |
| [HP-FFT](https://github.com/UCLA-VAST/HP-FFT-HLS) | Table 1, Figure 3 | commit `c4611b8` | no license file |
| [Spiral](https://www.spiral.net/hardware/dftgen.html) | Table 1, Figure 3, Table 3 | online generator | generated cores are "not for redistribution" |
| [FlexLLM](https://github.com/Crazy-James26/FlexLLM) | Table 1, Figure 4 | commit `8fb9bab` | no license file |
| [StreamNTT](https://github.com/applesforme/StreamNTT) | Table 2 | commit `a154bd4` | no license file |

## HP-FFT

We use the released designs for UF = 1, 2, 4, 8, 16, and 32, that is, W = 2 UF samples per cycle, with the settings of their `common.tcl` on our part and clock. The designs for UF = 1 and 2 are unchanged. With Vitis HLS 2023.2, the larger ones do not reach the interval of the design, so [`hpfft/make_variant.py`](hpfft/make_variant.py) edits pragmas and storage classes. No arithmetic and no loop changes:

| UF | W | Change |
| ---: | ---: | --- |
| 4 | 8 | The scratch arrays of the bit-reversal stage are `static`, and the stage is pipelined as a function with II = N/W |
| 8, 16, 32 | 16, 32, 64 | One inter-stage array is partitioned by 4 UF instead of 2 UF |

Under 2023.2, the top function never signals completion of the last transform. The flow therefore runs the RTL simulation with a bound, streams 33 transforms, and checks and measures the 32 that complete.

## Spiral

[`spiral/fetch.sh`](spiral/fetch.sh) requests each core from the web form of the generator with these settings: forward transform, single-precision floating point, fully streaming, W complex words per cycle, natural order at both ends, radix 2 (Table 3: 4 and 8), and the default BRAM budget of 1,000.

The generator runs on a university server that is sometimes down. On 2026-12-26 it did not answer from three different networks. If you have cores from an earlier run, place them under `spiral/upstream/` as `spiral_n<N>_w<W>.v` or `spiral_n<N>_w<W>_r<radix>.v`. The points without a core fail with a message and all others continue.

Every request numbers the modules of a core differently, so two downloads of the same core differ as text and can differ slightly in LUTs and clock.

## FlexLLM

[`flexllm/fetch.sh`](flexllm/fetch.sh) downloads the header with FlexLLM's Hadamard kernel and checks its checksum. [`flexllm/fht_top.cpp`](flexllm/fht_top.cpp) instantiates the kernel for decoding with the operators and pragmas of FlexLLM and connects it to streams. [`flexllm/shim/config.h`](flexllm/shim/config.h) defines the few constants of the FlexLLM project that the header needs. The points ending in `-raw` set the output scale to 1.

## StreamNTT

StreamNTT's generator writes a complete accelerator with HBM loaders. The paper compares one of its cores (`ntt_core`) without the loaders. The flow

1. generates the design for one channel with the authors' script,
2. compiles it with TAPA behind [`streamntt/ntt_kernel_top.cpp`](streamntt/ntt_kernel_top.cpp), which only exposes the streams of one core,
3. takes the RTL of `ntt_core` with its internal FIFOs ([`streamntt/closure.py`](streamntt/closure.py)),
4. simulates it with 22 transforms, with and without random stalls ([`streamntt/rtl_tb.py`](streamntt/rtl_tb.py)), and
5. places and routes it.
