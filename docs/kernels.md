# Kernels

All kernels in [`kernels/`](../kernels) read and write one `hls::stream` of beats. A beat is the group of *W* values that moves in one cycle: `swizzle::Beat<T, W>` with a member `lane[W]`. One call processes `BATCH` transforms back to back and accepts a new transform every *N/W* cycles (`fht_iter`: see below).

In all kernels, lane *l* of input beat *t* holds element *tW + l* of the current transform.

| Kernel | Transform | Structure | Output order |
| --- | --- | --- | --- |
| `fft_banked` | forward FFT, complex FP32 | one banked buffer per stage | natural |
| `fft_stream` | forward FFT, complex FP32 | transpositions with decreasing delays | natural with `NATURAL=1`, else lane *l* streams the block of bins `bitrev(l)*N/W ...` |
| `fht_banked`, `fht_stream` | Walsh-Hadamard, FP32 | as above | natural |
| `fht_iter` | Walsh-Hadamard, FP32 | one row of *W* butterflies reused for all stages | natural |
| `ntt_banked`, `ntt_stream` | forward negacyclic NTT modulo a prime *Q* | as above | bit-reversed, as in the Kyber and Dilithium reference code |

The transforms are not normalized, except the FHT with `NORMALIZE=1`, which scales by 1/sqrt(*N*).

**Banked or streaming?** The streaming pipelines have the lowest latency and storage, because the delays shrink from stage to stage. The banked pipelines repeat one stage structure. At *N* = 1,024 and *W* = 32 and 64 they routed at a higher clock in our runs. Both have the same throughput per cycle.

## Build options

[`scripts/run_hls.tcl`](../scripts/run_hls.tcl) reads these environment variables. The macros in the second column set the same options in your own build.

| Variable | Macro | Meaning |
| --- | --- | --- |
| `KERNEL` | | one of the kernels above |
| `LOG2N`, `LOG2W` | `SWZ_LOG2N`, `SWZ_LOG2W` | transform size and lanes, 1 <= log2 *W* < log2 *N*, *W* <= 256 |
| `BATCH` | `SWZ_BATCH` | transforms per call |
| `RADIX` | `SWZ_RADIX` | 2 (default), 4, or 8 for `fft_banked`, `fft_stream`, `fht_banked` |
| `NATURAL=1` | `SWZ_NATURAL_ORDER` | natural-order output of `fft_stream` (required for radix 4 and 8) |
| `Q` | `SWZ_Q` | NTT modulus *Q* = *k* 2<sup>*m*</sup> + 1 < 2<sup>32</sup>, 2*N* must divide *Q* - 1 |
| `NORMALIZE=1` | `SWZ_FHT_NORMALIZE` | scale the FHT by 1/sqrt(*N*) |
| `ADDSUB=dsp` | `SWIZZLE_DSP_ADDSUB` | floating-point additions in DSPs instead of LUTs |
| `FMUL=fulldsp` | `SWIZZLE_FMUL_IMPL` | floating-point multipliers with 2 DSPs instead of 3 |
| `STYLE` | `SWIZZLE_PIPELINE_STYLE` | pipeline style: `flp` (default), `frp`, or `stp` |
| `CLOCK`, `PART` | | clock period in ns and device |
| `COSIM=1` | | run RTL cosimulation |
| `PRJ` | | project directory |

Keep the default pipeline style unless timing requires another one. With stalled pipelines (`stp`), the last beats of a call stay in the pipeline until the next call delivers data.

## Higher radix

With `RADIX=4` or `8`, each stage computes two or three radix-2 stages in one step and needs fewer general multipliers. When the radix does not divide *N* evenly, the last stage takes the remaining factor: radix 8 at *N* = 1,024 uses the stages (8, 8, 8, 2). A radix-2<sup>K</sup> stage needs *W* >= 2<sup>K</sup>. The banked pipelines also need *N* >= 2<sup>K</sup>*W*.

In C++, the plan is the last template argument of the pipelines:

```cpp
swizzle::banked_pipeline<swizzle::Fft, 10, 4, 32, swizzle::Radix<4> >(in, out);
swizzle::banked_pipeline<swizzle::Fft, 10, 4, 32, swizzle::Stages<8, 8, 4, 4> >(in, out);
```
