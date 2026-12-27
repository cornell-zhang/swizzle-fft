# Table 3: Radix-4/8 Streaming FFT vs. Spiral

Compares radix-4 and radix-8 streaming FFTs at N = 1,024 with Spiral cores of the same radix. Radix 8 uses the stages (8, 8, 8, 2).

**Points:** 12. **Tool time:** about 13 hours, 2.5 hours with 12 jobs.

| Side | Points | Source |
| --- | --- | --- |
| Ours | `fft-stream-n1024-w<W>-r<radix>` | [`kernels/fft_stream.cpp`](../../kernels/fft_stream.cpp) with [`stream_radix.h`](../../include/swizzle/stream_radix.h) |
| Spiral | `spiral-n1024-w<W>-r<radix>` | [`baselines/spiral`](../baselines/README.md#spiral) |

Spiral's multipliers use 2 DSPs, so our designs here use `FMUL=fulldsp`, also with 2 DSPs. All other tables use 3-DSP multipliers.

## Run

From the root of the repository, with Vitis in `PATH` ([setup](../README.md#setup-environment-est-time-10-mins-plus-vitis)):

```bash
sh artifact/table3/run.sh -j 12
```

If the Spiral generator does not answer, the six Spiral points fail and the report shows `--` for them. Our side does not depend on them.

To print the report again, or to compute it from the paper data without any run:

```bash
python3 artifact/table3/report.py
python3 artifact/table3/report.py --data paper
```

## Expected result

Ours / Spiral:

| Radix |  W | Latency (cycles) | Throughput (GSa/s) |       DSP | LUT ratio |     BRAM |
|------:|---:|-----------------:|-------------------:|----------:|----------:|---------:|
|     4 |  8 |        621 / 710 |        2.46 / 2.88 | 184 / 192 |      1.17 | 52 / 132 |
|     4 | 16 |        376 / 469 |        4.81 / 5.17 | 344 / 336 |      1.20 | 48 / 232 |
|     4 | 32 |        253 / 349 |       9.57 / 10.38 | 680 / 672 |      1.18 |  0 / 416 |
|     8 |  8 |        658 / 759 |        2.52 / 3.04 | 184 / 168 |      1.19 | 44 / 116 |
|     8 | 16 |        405 / 516 |        4.81 / 5.56 | 316 / 336 |      1.17 | 52 / 232 |
|     8 | 32 |        278 / 392 |       8.95 / 10.65 | 632 / 672 |      1.16 |  0 / 408 |

Statements in the text (Section 5.1):

| Statement in the paper                 |      Paper |       Here |
|----------------------------------------|-----------:|-----------:|
| Radix-4, fewer latency cycles          | 1.14-1.38x | 1.14-1.38x |
| Radix-8, fewer latency cycles          | 1.15-1.41x | 1.15-1.41x |
| Radix-4, throughput relative to Spiral | 0.85-0.93x | 0.85-0.93x |
| Radix-8, throughput relative to Spiral | 0.83-0.86x | 0.83-0.86x |
| LUT ratio                              | 1.16-1.20x | 1.16-1.20x |
| BRAM at W = 32                         |          0 |          0 |
