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
| HP-FFT    |   256 |  2 |               0.60 |        4.657 |      1,527 |      140.5 |   327.9 |
| Spiral    |   256 |  2 |               0.97 |        1.495 |        722 |        128 |   483.1 |
| Streaming |   256 |  2 |               0.65 |        1.801 |        582 |        128 |   323.1 |
| Banked    |   256 |  2 |               0.70 |        2.569 |        904 |        128 |   351.9 |
| HP-FFT    |   256 |  4 |               1.14 |        2.310 |        766 |       74.5 |   331.6 |
| Spiral    |   256 |  4 |               1.62 |        1.186 |        481 |         64 |   405.7 |
| Streaming |   256 |  4 |               1.31 |        1.123 |        369 |         64 |   328.6 |
| Banked    |   256 |  4 |               1.29 |        1.634 |        527 |         64 |   322.5 |
| HP-FFT    |   256 |  8 |               1.90 |        1.311 |        408 |         42 |   311.1 |
| Spiral    |   256 |  8 |               2.75 |        1.067 |        367 |         32 |   344.1 |
| Streaming |   256 |  8 |               2.56 |        0.793 |        254 |         32 |   320.2 |
| Banked    |   256 |  8 |               2.48 |        1.086 |        336 |         32 |   309.4 |
| HP-FFT    |   256 | 16 |               2.87 |        0.922 |        269 |         26 |   291.9 |
| Spiral    |   256 | 16 |               5.41 |        0.908 |        307 |         16 |   338.1 |
| Streaming |   256 | 16 |               4.84 |        0.638 |        193 |         16 |   302.4 |
| Banked    |   256 | 16 |               4.90 |        0.781 |        239 |         16 |   306.0 |
| HP-FFT    |   256 | 32 |               3.49 |        0.795 |        195 |         18 |   245.4 |
| Spiral    |   256 | 32 |              10.39 |        0.828 |        269 |          8 |   324.8 |
| Streaming |   256 | 32 |               9.01 |        0.575 |        162 |          8 |   281.7 |
| Banked    |   256 | 32 |               8.33 |        0.738 |        192 |          8 |   260.3 |
| HP-FFT    |   256 | 64 |               2.48 |        1.159 |        157 |         14 |   135.5 |
| Spiral    |   256 | 64 |              20.16 |        0.778 |        245 |          4 |   315.0 |
| Streaming |   256 | 64 |              18.28 |        0.529 |        151 |          4 |   285.6 |
| Banked    |   256 | 64 |              15.62 |        0.684 |        167 |          4 |   244.1 |
| HP-FFT    | 1,024 |  2 |               0.63 |       20.919 |      6,809 |      525.5 |   325.5 |
| Spiral    | 1,024 |  2 |               0.85 |        5.012 |      2,128 |        512 |   424.6 |
| Streaming | 1,024 |  2 |               0.64 |        6.182 |      1,966 |        512 |   318.0 |
| Banked    | 1,024 |  2 |               0.69 |       10.947 |      3,758 |        512 |   343.3 |
| HP-FFT    | 1,024 |  4 |               1.21 |       10.293 |      3,234 |        266 |   314.2 |
| Spiral    | 1,024 |  4 |               1.61 |        3.044 |      1,223 |        256 |   401.8 |
| Streaming | 1,024 |  4 |               1.25 |        3.462 |      1,084 |        256 |   313.1 |
| Banked    | 1,024 |  4 |               1.27 |        6.237 |      1,976 |        256 |   316.8 |
| HP-FFT    | 1,024 |  8 |               1.38 |        8.396 |      1,560 |        138 |   185.8 |
| Spiral    | 1,024 |  8 |               2.63 |        2.363 |        777 |        128 |   328.8 |
| Streaming | 1,024 |  8 |               2.48 |        2.036 |        632 |        128 |   310.4 |
| Banked    | 1,024 |  8 |               2.51 |        3.441 |      1,080 |        128 |   313.9 |
| HP-FFT    | 1,024 | 16 |               3.31 |        3.919 |        937 |         74 |   239.1 |
| Spiral    | 1,024 | 16 |               5.23 |        1.685 |        551 |         64 |   327.0 |
| Streaming | 1,024 | 16 |               4.74 |        1.361 |        403 |         64 |   296.0 |
| Banked    | 1,024 | 16 |               4.83 |        2.091 |        631 |         64 |   301.8 |
| HP-FFT    | 1,024 | 32 |               4.76 |        2.627 |        513 |         42 |   195.3 |
| Spiral    | 1,024 | 32 |              10.29 |        1.353 |        435 |         32 |   321.5 |
| Streaming | 1,024 | 32 |               8.48 |        1.087 |        288 |         32 |   265.0 |
| Banked    | 1,024 | 32 |               9.10 |        1.434 |        408 |         32 |   284.5 |
| HP-FFT    | 1,024 | 64 |               4.87 |        2.710 |        335 |         26 |   123.6 |
| Spiral    | 1,024 | 64 |              19.78 |        1.194 |        369 |         16 |   309.0 |
| Streaming | 1,024 | 64 |              12.63 |        1.150 |        227 |         16 |   197.4 |
| Banked    | 1,024 | 64 |              14.07 |        1.342 |        295 |         16 |   219.9 |

Statements in the text (Section 5.1):

| Statement in the paper                             |           Paper |            Here |
|----------------------------------------------------|----------------:|----------------:|
| N = 256, W = 64: streaming throughput (GSa/s)      |           18.28 |           18.28 |
| N = 256: streaming throughput over HP-FFT, up to   |           7.38x |           7.38x |
| N = 256: streaming latency reduction, up to        |           2.59x |           2.59x |
| N = 256: banked throughput over HP-FFT, up to      |           6.31x |           6.31x |
| N = 1,024, W = 64: streaming throughput (GSa/s)    |           12.63 |           12.63 |
| N = 1,024: streaming throughput over HP-FFT, up to |           2.60x |           2.60x |
| N = 1,024: streaming latency reduction, up to      |           4.12x |           4.12x |
| N = 1,024: banked throughput over HP-FFT, up to    |           2.89x |           2.89x |
| HP-FFT: cycles added to I = N/W                    |         10-13.5 |         10-13.5 |
| Streaming throughput relative to Spiral            |      0.64-0.94x |      0.64-0.94x |
| Streaming latency cycles below Spiral              |       7.6-39.8% |       7.6-39.8% |
| Streaming latency in time vs. Spiral               | -32.0 to +23.4% | -32.0 to +23.4% |

**The point N = 256, W = 64 of the streaming FFT.** The figure uses this design with free-running pipelines (`STYLE=frp`), the point `fft-stream-n256-w64-frp`, while all other points use the default flushing pipelines. With the default, the design is at the limit of what Vivado can route. In the run for the paper, 240,651 nets were left in conflict, so there was no valid clock. In our [rerun](../verification), it routed without conflicts at 241.0 MHz, which is 15.42 GSa/s and 0.593 us instead of the 18.28 GSa/s and 0.529 us in the figure. The two runs have the same RTL up to the names of modules and registers, and Vivado warned about high congestion in both. To try it, run `python3 artifact/scripts/run.py fft-stream-n256-w64`.
