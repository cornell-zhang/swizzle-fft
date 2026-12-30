# Figure 4: Fast Hadamard Transforms

Latency over throughput of FlexLLM's FHT kernel, our iterative kernel, and our two pipelines for N = 8,192 and W = 8, 16, and 32.

**Points:** 18: 12 in the figure and 6 without normalization (Section 5.2). **Tool time:** about 14 hours, 1.5 hours with 12 jobs.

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
| Iterative |  8 |              0.323 |        25.38 |      8,864 |       8868 |   349.3 |  10,254 |   9,470 |  32 |   32 |
| Streaming |  8 |              2.772 |        10.89 |      3,775 |       1024 |   346.5 |  33,551 |  55,092 | 208 |   56 |
| Banked    |  8 |              2.593 |        24.25 |      7,861 |       1024 |   324.1 |  31,928 |  47,822 | 208 |  416 |
| FlexLLM   | 16 |              0.260 |        31.51 |     11,205 |      11210 |   355.6 |  18,889 |  17,045 |  64 |   87 |
| Iterative | 16 |              0.607 |        13.49 |      4,512 |       4516 |   334.4 |  20,400 |  18,724 |  64 |   64 |
| Streaming | 16 |              5.264 |         6.01 |      1,978 |        512 |   329.0 |  64,845 | 106,743 | 416 |   64 |
| Banked    | 16 |              5.325 |        12.08 |      4,021 |        512 |   332.8 |  62,232 |  94,511 | 416 |  416 |
| FlexLLM   | 32 |              0.444 |        18.43 |      5,701 |       5706 |   309.4 |  37,611 |  33,908 | 128 |  171 |
| Iterative | 32 |              1.101 |         7.43 |      2,336 |       2340 |   314.6 |  40,680 |  37,174 | 128 |  128 |
| Streaming | 32 |              9.789 |         3.52 |      1,076 |        256 |   305.9 | 130,070 | 208,346 | 832 |   32 |
| Banked    | 32 |              9.894 |         6.79 |      2,101 |        256 |   309.2 | 124,079 | 187,806 | 832 |  416 |

Without normalization (not plotted, Section 5.2):

| Design    |  W | Throughput (GSa/s) | Latency (us) | L (cycles) | I (cycles) | f (MHz) |    LUT |     FF | DSP | BRAM |
|-----------|---:|-------------------:|-------------:|-----------:|-----------:|--------:|-------:|-------:|----:|-----:|
| FlexLLM   |  8 |              0.140 |        58.36 |     22,187 |      22191 |   380.2 |  3,345 |  5,217 |  32 |   45 |
| Iterative |  8 |              0.334 |        24.53 |      8,852 |       8856 |   360.9 |  4,202 |  6,330 |  32 |   32 |
| FlexLLM   | 16 |              0.269 |        30.47 |     11,192 |      11196 |   367.3 |  6,545 | 10,833 |  64 |   87 |
| Iterative | 16 |              0.668 |        12.25 |      4,500 |       4504 |   367.2 |  8,344 | 12,467 |  64 |   64 |
| FlexLLM   | 32 |              0.514 |        15.93 |      5,688 |       5692 |   357.1 | 12,966 | 21,521 | 128 |  171 |
| Iterative | 32 |              1.122 |         7.29 |      2,324 |       2328 |   318.9 | 16,585 | 24,741 | 128 |  128 |
