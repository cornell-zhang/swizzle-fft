# Table 4: Ablation of the Radix-2 FFT

Changes one mechanism of the banked FFT at a time, at N = 1,024 and W = 64.

**Points:** 5, two of them shared with Figure 3. **Tool time:** about 34 hours, 9 hours with 5 jobs. Every design needs about 30 GB of memory, and the cyclic one 35 GB.

| Row | Point | Stage buffer |
| --- | --- | --- |
| Ours, Banked | `fft-banked-n1024-w64` | [`StageBuffer`](../../include/swizzle/stage_buffer.h) |
| Ours, Streaming | `fft-stream-n1024-w64` | none, uses [transpositions](../../include/swizzle/transposition.h) |
| No overlap | `fft-banked-n1024-w64-nooverlap` | reads a block only after it has been written completely |
| Runtime writes | `fft-banked-n1024-w64-runtimewrite` | computes the bank of every write at run time |
| Cyclic, HLS default | `fft-banked-n1024-w64-cyclic` | cyclic banks, HLS resolves the conflicts |

[`ablation.h`](ablation.h) has the three variants of the buffer, and [`fft_banked_ablation.cpp`](fft_banked_ablation.cpp) puts them into the otherwise unchanged kernel. All variants compute correct results:

```bash
make -C artifact/table4 -j8        # functional simulation, no Vitis needed, a few seconds
```

## Run

From the root of the repository, with Vitis in `PATH` ([setup](../README.md#setup-environment-est-time-10-mins-plus-vitis)):

```bash
sh artifact/table4/run.sh -j 5
```

To print the report again, or to compute it from the paper data without any run:

```bash
python3 artifact/table4/report.py
python3 artifact/table4/report.py --data paper
```

## Expected result

| Variant             | II |  I |   L | Throughput (GSa/s) |     LUT |        FF |
|---------------------|---:|---:|----:|-------------------:|--------:|----------:|
| Ours, Banked        |  1 | 16 | 295 |              14.35 | 854,734 |   916,320 |
| Ours, Streaming     |  1 | 16 | 227 |              13.47 | 781,427 |   879,417 |
| No overlap          |  1 | 16 | 365 |              13.79 | 855,141 |   916,841 |
| Runtime writes      |  2 | 31 | 418 |               6.26 | 869,237 |   881,601 |
| Cyclic, HLS default |  1 | 16 | 385 |              11.67 | 975,253 | 1,368,230 |

II is the largest initiation interval of a loop, *I* the interval between transforms, and *L* the latency, both in cycles.

Statements in the text (Section 5.1):

| Statement in the paper     | Paper | Here |
|----------------------------|------:|-----:|
| No overlap, latency        |  +24% | +24% |
| Runtime writes, throughput |  -56% | -56% |
| Runtime writes, latency    |  +42% | +42% |
| Cyclic, latency            |  +31% | +31% |
| Cyclic, throughput         |  -19% | -19% |
| Cyclic, LUT                |  +14% | +14% |
| Cyclic, FF                 |  +49% | +49% |
| Streaming, latency         |  -23% | -23% |
| Streaming, throughput      |   -6% |  -6% |

The two designs of this table that also appear in Figure 3 were placed and routed twice for the paper, on two machines. The cycles are the same and the clocks differ: the streaming design reached 210.5 MHz here and 197.4 MHz in Figure 3 (13.47 and 12.63 GSa/s).
