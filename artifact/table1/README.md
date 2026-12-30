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

| Design    | f (MHz) |  I | Latency (us) | Throughput (GSa/s) |     LUT |      FF |   DSP | BRAM |
|-----------|--------:|---:|-------------:|-------------------:|--------:|--------:|------:|-----:|
| HP-FFT    |   201.4 | 42 |         2.55 |               4.91 | 475,350 | 415,020 | 1,314 |  672 |
| Spiral    |   321.5 | 32 |         1.35 |              10.29 | 341,190 | 506,821 |   856 |  576 |
| Streaming |   289.0 | 32 |         1.00 |               9.25 | 398,428 | 453,688 | 1,314 |    0 |
| Banked    |   279.3 | 32 |         1.46 |               8.94 | 444,868 | 461,564 | 1,536 |    0 |

**FHT, N = 8,192, W = 32**

| Design    | f (MHz) |    I | Latency (us) | Throughput (GSa/s) |     LUT |      FF | DSP | BRAM |
|-----------|--------:|-----:|-------------:|-------------------:|--------:|--------:|----:|-----:|
| FlexLLM   |   309.4 | 5706 |        18.43 |               0.44 |  37,611 |  33,908 | 128 |  171 |
| Iterative |   314.6 | 2340 |         7.43 |               1.10 |  40,680 |  37,174 | 128 |  128 |
| Streaming |   305.9 |  256 |         3.52 |               9.79 | 130,070 | 208,346 | 832 |   32 |
| Banked    |   309.2 |  256 |         6.79 |               9.89 | 124,079 | 187,806 | 832 |  416 |

FlexLLM and the iterative kernel start a transform only after the last output of the previous one, so their interval is slightly longer than their latency.
