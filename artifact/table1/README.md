# Table 1: FFT and Normalized FHT at W = 32

Compares the routed designs at 32 lanes: the 1,024-point FFT with HP-FFT and Spiral, and the 8,192-point FHT with FlexLLM.

**Points:** 8, all shared with Figures 3 and 4. **Tool time:** about 15 hours, 3.5 hours with 8 jobs.

| Row | Point | Source |
| --- | --- | --- |
| FFT, HP-FFT | `hpfft-n1024-w32` | [`baselines/hpfft`](../baselines/hpfft), UF = 16 |
| FFT, Spiral | `spiral-n1024-w32` | [`baselines/spiral`](../baselines/spiral) |
| FFT, Streaming | `fft-stream-n1024-w32` | [`kernels/fft_stream.cpp`](../../kernels/fft_stream.cpp) |
| FFT, Banked | `fft-banked-n1024-w32` | [`kernels/fft_banked.cpp`](../../kernels/fft_banked.cpp) |
| FHT, FlexLLM | `flexllm-n8192-w32` | [`baselines/flexllm`](../baselines/flexllm) |
| FHT, Iterative | `fht-iter-n8192-w32` | [`kernels/fht_iter.cpp`](../../kernels/fht_iter.cpp) |
| FHT, Streaming | `fht-stream-n8192-w32` | [`kernels/fht_stream.cpp`](../../kernels/fht_stream.cpp) |
| FHT, Banked | `fht-banked-n8192-w32` | [`kernels/fht_banked.cpp`](../../kernels/fht_banked.cpp) |

The floating-point operators match within each group. FFT additions use LUTs and multipliers use 3 DSPs, as in HP-FFT (Spiral has its own operators). FHT additions use DSPs, as in FlexLLM, and all outputs are scaled by 1/sqrt(N).

## Run

From the root of the repository, with Vitis in `PATH` ([setup](../README.md#setup-environment-est-time-10-mins-plus-vitis)):

```bash
sh artifact/table1/run.sh -j 8
```

To print the report again, or to compute it from the paper data without any run:

```bash
python3 artifact/table1/report.py
python3 artifact/table1/report.py --data paper
```

## Expected result

**FFT, N = 1,024, W = 32**

| Design    | f (MHz) | II | Latency (us) | Throughput (GSa/s) |     LUT |      FF |   DSP | BRAM |
|-----------|--------:|---:|-------------:|-------------------:|--------:|--------:|------:|-----:|
| HP-FFT    |   195.3 | 42 |         2.63 |               4.76 | 474,705 | 415,162 | 1,314 |  672 |
| Spiral    |   321.5 | 32 |         1.35 |              10.29 | 341,190 | 506,821 |   856 |  576 |
| Streaming |   265.0 | 32 |         1.09 |               8.48 | 398,110 | 453,621 | 1,314 |    0 |
| Banked    |   284.5 | 32 |         1.43 |               9.10 | 444,763 | 461,311 | 1,536 |    0 |

**FHT, N = 8,192, W = 32**

| Design    | f (MHz) |   II | Latency (us) | Throughput (GSa/s) |     LUT |      FF | DSP | BRAM |
|-----------|--------:|-----:|-------------:|-------------------:|--------:|--------:|----:|-----:|
| FlexLLM   |   309.4 | 5706 |        18.43 |               0.44 |  37,611 |  33,908 | 128 |  171 |
| Iterative |   311.2 | 2340 |         7.51 |               1.09 |  40,674 |  37,171 | 128 |  128 |
| Streaming |   305.9 |  256 |         3.52 |               9.79 | 130,070 | 208,346 | 832 |   32 |
| Banked    |   301.9 |  256 |         6.96 |               9.66 | 124,232 | 187,760 | 832 |  416 |

Statements in the text (Section 5.1):

| Statement in the paper                 | Paper |  Here |
|----------------------------------------|------:|------:|
| Streaming FFT, LUTs saved over HP-FFT  | 16.1% | 16.1% |
| Streaming FFT, DSPs relative to HP-FFT | 1.00x | 1.00x |
| Streaming FFT, BRAM                    |     0 |     0 |

FlexLLM and the iterative kernel start a transform only after the last output of the previous one, so their interval is slightly longer than their latency.
