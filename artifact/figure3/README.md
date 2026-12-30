# Figure 3: Natural-Order FFTs

Latency over throughput of HP-FFT, Spiral, and the streaming and banked FFTs for N = 256 and 1,024 and W = 2, 4, 8, 16, 32, and 64.

**Points:** 48. **Tool time:** about 77 hours, 7 hours with 16 jobs.

| Curve | Points | Source |
| --- | --- | --- |
| HP-FFT | `hpfft-n<N>-w<W>` | [`baselines/hpfft`](../baselines/README.md#hp-fft), UF = W/2 |
| Spiral | `spiral-n<N>-w<W>` | [`baselines/spiral`](../baselines/README.md#spiral) |
| Streaming | `fft-stream-n<N>-w<W>` | [`kernels/fft_stream.cpp`](../../kernels/fft_stream.cpp), `NATURAL=1` |
| Banked | `fft-banked-n<N>-w<W>` | [`kernels/fft_banked.cpp`](../../kernels/fft_banked.cpp) |

## Run

From the root of the repository, with Vitis in `PATH` ([setup](../README.md#setup-environment-est-time-10-mins-plus-vitis)):

```bash
sh artifact/figure3/run.sh -j 16
```

A quick subset, the four designs at N = 256 and W = 2 (about 40 minutes):

```bash
python3 artifact/scripts/run.py -j 4 'hpfft-n256-w2' 'spiral-n256-w2' 'fft-*-n256-w2'
```

The plot is written to `artifact/figure3/out/figure3.pdf` and contains all points that have finished.

To print the report again, or to compute it from the paper data without any run:

```bash
python3 artifact/figure3/report.py
python3 artifact/figure3/report.py --data paper
```

## Expected result

<img src="paper.png" width="500"/>

| Design    |     N |  W | Throughput (GSa/s) | Latency (us) | L (cycles) | I (cycles) | f (MHz) |
|-----------|------:|---:|-------------------:|-------------:|-----------:|-----------:|--------:|
| HP-FFT    |   256 |  2 |               0.63 |        4.416 |      1,527 |      140.5 |   345.8 |
| Spiral    |   256 |  2 |               0.97 |        1.495 |        722 |        128 |   483.1 |
| Streaming |   256 |  2 |               0.67 |        1.737 |        582 |        128 |   335.0 |
| Banked    |   256 |  2 |               0.65 |        2.772 |        904 |        128 |   326.1 |
| HP-FFT    |   256 |  4 |               1.10 |        2.387 |        766 |       74.5 |   320.9 |
| Spiral    |   256 |  4 |               1.62 |        1.186 |        481 |         64 |   405.7 |
| Streaming |   256 |  4 |               1.32 |        1.117 |        369 |         64 |   330.4 |
| Banked    |   256 |  4 |               1.25 |        1.685 |        527 |         64 |   312.7 |
| HP-FFT    |   256 |  8 |               1.85 |        1.344 |        408 |         42 |   303.5 |
| Spiral    |   256 |  8 |               2.75 |        1.067 |        367 |         32 |   344.1 |
| Streaming |   256 |  8 |               2.53 |        0.803 |        254 |         32 |   316.5 |
| Banked    |   256 |  8 |               2.54 |        1.059 |        336 |         32 |   317.3 |
| HP-FFT    |   256 | 16 |               2.97 |        0.892 |        269 |         26 |   301.7 |
| Spiral    |   256 | 16 |               5.41 |        0.908 |        307 |         16 |   338.1 |
| Streaming |   256 | 16 |               4.80 |        0.643 |        193 |         16 |   300.1 |
| Banked    |   256 | 16 |               4.83 |        0.791 |        239 |         16 |   302.0 |
| HP-FFT    |   256 | 32 |               3.64 |        0.761 |        195 |         18 |   256.1 |
| Spiral    |   256 | 32 |              10.39 |        0.828 |        269 |          8 |   324.8 |
| Streaming |   256 | 32 |               9.43 |        0.550 |        162 |          8 |   294.7 |
| Banked    |   256 | 32 |               9.23 |        0.666 |        192 |          8 |   288.4 |
| HP-FFT    |   256 | 64 |               2.39 |        1.199 |        157 |         14 |   130.9 |
| Spiral    |   256 | 64 |              20.16 |        0.778 |        245 |          4 |   315.0 |
| Streaming |   256 | 64 |              18.28 |        0.529 |        151 |          4 |   285.6 |
| Banked    |   256 | 64 |              15.50 |        0.690 |        167 |          4 |   242.2 |
| HP-FFT    | 1,024 |  2 |               0.63 |       20.919 |      6,809 |      525.5 |   325.5 |
| Spiral    | 1,024 |  2 |               0.85 |        5.012 |      2,128 |        512 |   424.6 |
| Streaming | 1,024 |  2 |               0.65 |        6.057 |      1,966 |        512 |   324.6 |
| Banked    | 1,024 |  2 |               0.70 |       10.796 |      3,758 |        512 |   348.1 |
| HP-FFT    | 1,024 |  4 |               1.24 |       10.040 |      3,234 |        266 |   322.1 |
| Spiral    | 1,024 |  4 |               1.61 |        3.044 |      1,223 |        256 |   401.8 |
| Streaming | 1,024 |  4 |               1.28 |        3.397 |      1,084 |        256 |   319.1 |
| Banked    | 1,024 |  4 |               1.27 |        6.220 |      1,976 |        256 |   317.7 |
| HP-FFT    | 1,024 |  8 |               1.38 |        8.374 |      1,560 |        138 |   186.3 |
| Spiral    | 1,024 |  8 |               2.63 |        2.363 |        777 |        128 |   328.8 |
| Streaming | 1,024 |  8 |               2.45 |        2.060 |        632 |        128 |   306.8 |
| Banked    | 1,024 |  8 |               2.43 |        3.555 |      1,080 |        128 |   303.8 |
| HP-FFT    | 1,024 | 16 |               3.43 |        3.784 |        937 |         74 |   247.6 |
| Spiral    | 1,024 | 16 |               5.23 |        1.685 |        551 |         64 |   327.0 |
| Streaming | 1,024 | 16 |               4.82 |        1.337 |        403 |         64 |   301.5 |
| Banked    | 1,024 | 16 |               4.84 |        2.085 |        631 |         64 |   302.7 |
| HP-FFT    | 1,024 | 32 |               4.91 |        2.547 |        513 |         42 |   201.4 |
| Spiral    | 1,024 | 32 |              10.29 |        1.353 |        435 |         32 |   321.5 |
| Streaming | 1,024 | 32 |               9.25 |        0.997 |        288 |         32 |   289.0 |
| Banked    | 1,024 | 32 |               8.94 |        1.461 |        408 |         32 |   279.3 |
| HP-FFT    | 1,024 | 64 |               5.35 |        2.465 |        335 |         26 |   135.9 |
| Spiral    | 1,024 | 64 |              19.78 |        1.194 |        369 |         16 |   309.0 |
| Streaming | 1,024 | 64 |              13.47 |        1.078 |        227 |         16 |   210.5 |
| Banked    | 1,024 | 64 |              14.35 |        1.316 |        295 |         16 |   224.2 |

**The point N = 256, W = 64 of the streaming FFT.** The figure uses this design with free-running pipelines (`STYLE=frp`), the point `fft-stream-n256-w64-frp`, while all other points use the default flushing pipelines. With the default, the design is at the limit of what Vivado can route. It routed at 241.0 MHz in the run for the paper, which is 15.42 GSa/s and 0.593 us instead of the 18.28 GSa/s and 0.529 us in the figure. In an [earlier run](../verification) of the same RTL, up to the names of modules and registers, 240,651 nets were left in conflict. To try it, run `python3 artifact/scripts/run.py fft-stream-n256-w64`.
