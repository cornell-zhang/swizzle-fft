# Figure 4: Fast Hadamard Transforms

Latency over throughput of FlexLLM's FHT kernel, our iterative kernel, and our two pipelines for N = 8,192 and W = 8, 16, and 32.

**Points:** 18: 12 in the figure and 6 without normalization, for a statement in the text. **Tool time:** about 14 hours, 1.5 hours with 12 jobs.

| Curve | Points | Source |
| --- | --- | --- |
| FlexLLM | `flexllm-n8192-w<W>` | [`baselines/flexllm`](../baselines/README.md#flexllm) |
| Iterative | `fht-iter-n8192-w<W>` | [`kernels/fht_iter.cpp`](../../kernels/fht_iter.cpp) |
| Streaming | `fht-stream-n8192-w<W>` | [`kernels/fht_stream.cpp`](../../kernels/fht_stream.cpp) |
| Banked | `fht-banked-n8192-w<W>` | [`kernels/fht_banked.cpp`](../../kernels/fht_banked.cpp) |
| no normalization | `flexllm-n8192-w<W>-raw`, `fht-iter-n8192-w<W>-raw` | as above |

All designs add and subtract with DSPs. FlexLLM and the iterative kernel use W butterflies at a time and process 3 transforms per call, the pipelines process 4.

## Run

From the root of the repository, with Vitis in `PATH` ([setup](../README.md#setup-environment-est-time-10-mins-plus-vitis)):

```bash
sh artifact/figure4/run.sh -j 12
```

The plot is written to `artifact/figure4/out/figure4.pdf`.

To print the report again, or to compute it from the paper data without any run:

```bash
python3 artifact/figure4/report.py
python3 artifact/figure4/report.py --data paper
```

## Expected result

<img src="paper.png" width="500"/>

| Design    |  W | Throughput (GSa/s) | Latency (us) | L (cycles) | I (cycles) | f (MHz) |     LUT |      FF | DSP | BRAM |
|-----------|---:|-------------------:|-------------:|-----------:|-----------:|--------:|--------:|--------:|----:|-----:|
| FlexLLM   |  8 |              0.116 |        70.45 |     22,200 |      22204 |   315.1 |   9,371 |   8,606 |  32 |   45 |
| Iterative |  8 |              0.294 |        27.82 |      8,864 |       8868 |   318.6 |  10,257 |   9,470 |  32 |   32 |
| Streaming |  8 |              2.772 |        10.89 |      3,775 |       1024 |   346.5 |  33,551 |  55,092 | 208 |   56 |
| Banked    |  8 |              2.814 |        22.35 |      7,861 |       1024 |   351.8 |  31,926 |  47,829 | 208 |  416 |
| FlexLLM   | 16 |              0.260 |        31.51 |     11,205 |      11210 |   355.6 |  18,889 |  17,045 |  64 |   87 |
| Iterative | 16 |              0.602 |        13.60 |      4,512 |       4516 |   331.7 |  20,395 |  18,732 |  64 |   64 |
| Streaming | 16 |              5.264 |         6.01 |      1,978 |        512 |   329.0 |  64,845 | 106,743 | 416 |   64 |
| Banked    | 16 |              5.163 |        12.46 |      4,021 |        512 |   322.7 |  62,221 |  94,487 | 416 |  416 |
| FlexLLM   | 32 |              0.444 |        18.43 |      5,701 |       5706 |   309.4 |  37,611 |  33,908 | 128 |  171 |
| Iterative | 32 |              1.089 |         7.51 |      2,336 |       2340 |   311.2 |  40,674 |  37,171 | 128 |  128 |
| Streaming | 32 |              9.789 |         3.52 |      1,076 |        256 |   305.9 | 130,070 | 208,346 | 832 |   32 |
| Banked    | 32 |              9.661 |         6.96 |      2,101 |        256 |   301.9 | 124,232 | 187,760 | 832 |  416 |

Without normalization (not plotted, Section 5.2):

| Design    |  W | Throughput (GSa/s) | Latency (us) | L (cycles) | I (cycles) | f (MHz) |    LUT |     FF | DSP | BRAM |
|-----------|---:|-------------------:|-------------:|-----------:|-----------:|--------:|-------:|-------:|----:|-----:|
| FlexLLM   |  8 |              0.140 |        58.36 |     22,187 |      22191 |   380.2 |  3,345 |  5,217 |  32 |   45 |
| Iterative |  8 |              0.297 |        27.61 |      8,852 |       8856 |   320.6 |  4,204 |  6,330 |  32 |   32 |
| FlexLLM   | 16 |              0.269 |        30.47 |     11,192 |      11196 |   367.3 |  6,545 | 10,833 |  64 |   87 |
| Iterative | 16 |              0.614 |        13.33 |      4,500 |       4504 |   337.6 |  8,343 | 12,457 |  64 |   64 |
| FlexLLM   | 32 |              0.514 |        15.93 |      5,688 |       5692 |   357.1 | 12,966 | 21,521 | 128 |  171 |
| Iterative | 32 |              1.195 |         6.84 |      2,324 |       2328 |   339.7 | 16,584 | 24,735 | 128 |  128 |

Statements in the text (Section 5.2):

| Statement in the paper                            |      Paper |       Here |
|---------------------------------------------------|-----------:|-----------:|
| Iterative throughput over FlexLLM                 | 2.32-2.53x | 2.32-2.53x |
| Iterative latency reduction                       | 2.32-2.53x | 2.32-2.53x |
| Iterative, most BRAM saved                        |      28.9% |      28.9% |
| Iterative throughput over FlexLLM, not normalized | 2.11-2.33x | 2.11-2.33x |
| Streaming throughput over FlexLLM, up to          |      23.8x |      23.8x |
| Streaming DSPs relative to FlexLLM                |       6.5x |       6.5x |
