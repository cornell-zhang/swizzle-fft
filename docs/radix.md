# Choosing the Radix

The default is radix 2. A radix-4 or radix-8 stage computes two or three radix-2 stages in one step, with fewer multipliers and buffers. The results and the throughput per cycle stay the same.

## For a kernel

Set `RADIX` for the HLS flow:

```bash
KERNEL=fft_stream LOG2N=10 LOG2W=4 NATURAL=1 RADIX=4 vitis_hls -f scripts/run_hls.tcl
```

In your own build, define the macro `SWZ_RADIX`. This is the same design:

```
-DSWZ_LOG2N=10 -DSWZ_LOG2W=4 -DSWZ_NATURAL_ORDER -DSWZ_RADIX=4
```

`fft_stream` needs `NATURAL=1` for radix 4 and 8.

## In C++

The pipelines take a **plan** as their last template argument:

| Plan | Meaning |
| --- | --- |
| `swizzle::Radix<4>` | Radix 4 in every stage. If this does not divide *N* evenly, the last stage takes the remaining factor: `Radix<8>` at *N* = 1,024 is `Stages<8, 8, 8, 2>` |
| `swizzle::Stages<8, 8, 4, 4>` | One radix per stage, first stage first. The radices must multiply to *N* |

**Banked pipeline.** Add the plan to `banked_pipeline`. The output order does not depend on it:

```cpp
swizzle::banked_pipeline<swizzle::Fft, 10, 4, BATCH, swizzle::Radix<4> >(in, reversed);
swizzle::bitrev_reorder<swizzle::cfloat, 10, 4, swizzle::IdentityOrder, BATCH * 64>(reversed, out);
```

**Streaming pipeline.** Use `stream_radix_pipeline` from `swizzle/stream_radix.h` instead of `stream_pipeline`. Its output order depends on the plan, so give the same plan to the reorder:

```cpp
using Plan = swizzle::Stages<8, 8, 4, 4>;
swizzle::stream_radix_pipeline<swizzle::Fft, 10, 4, BATCH, Plan>(in, unordered);
swizzle::bitrev_reorder<swizzle::cfloat, 10, 4, swizzle::StreamRadixOrder<10, 4, Plan>, BATCH * 64>(
    unordered, out);
```

[`examples/radix`](../examples/radix/radix.cpp) is a complete FFT with the plan as a template argument. It checks both pipelines with radix 2, 4, 8, and a mixed plan:

```bash
make -C examples radix
```

## What is supported

| Transform | Pipeline | Radix | Kernel option |
| --- | --- | --- | --- |
| FFT | banked, streaming | 2, 4, 8, mixed | `RADIX` of `fft_banked`, `fft_stream` |
| FHT | banked | 2, 4, 8, mixed | `RADIX` of `fht_banked` |
| FHT | streaming | 2, 4, 8, mixed | C++ only: `fht_stream` is radix 2 |
| FHT | iterative | 2 | |
| NTT | banked, streaming | 2 | |

Mixed plans are available in C++ only. A kernel that does not support the selected `RADIX` stops with an error.

## Constraints

For a stage of radix *P*:

| Pipeline | Constraint | Error if violated |
| --- | --- | --- |
| Banked | *P* <= *W* | `a radix-2^K butterfly needs W >= 2^K lanes` |
| Banked | *N*/*P* >= *W* | `a radix-2^K stage needs N/2^K >= W` |
| Streaming | *P* <= *W* | `every radix must be at most W` |
| Both | the plan multiplies to *N* | `the radices of the plan must multiply to N` |
| Both, FFT | *P* <= 8 | `internal rotations are implemented up to radix 8` |

All of them are checked at compile time.

## Which radix to use

Measured after place and route on an Alveo U280 (Vitis 2023.2, *N* = 1,024, *W* = 16, natural order, `FMUL=fulldsp`). All designs start a transform every 64 cycles:

| Pipeline | Radix | Latency (cycles) | Clock (MHz) | LUT | FF | DSP | BRAM |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Streaming | 2 | 411 | 303.6 | 203,973 | 243,402 | 444 | 61 |
| Streaming | 4 | 376 | 300.9 | 188,956 | 187,705 | 344 | 48 |
| Streaming | 8 | 405 | 300.5 | 190,568 | 207,269 | 316 | 52 |
| Banked | 2 | 639 | 303.1 | 248,757 | 244,596 | 512 | 34 |
| Banked | 4 | 489 | 303.1 | 206,991 | 172,617 | 384 | 36 |
| Banked | 8 | 463 | 302.6 | 209,423 | 187,327 | 368 | 42 |

Radix 4 is a good first choice when *W* >= 4: it has the fewest LUTs and FFs here. Radix 8 saves a few more DSPs. The gains depend on *N* and *W*, so compare the designs at your size. The radix-4 and radix-8 streaming rows are also in [Table 3](../artifact/table3) of the paper.
