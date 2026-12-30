# Table 2: NTT Performance and Resources per Core

Compares one StreamNTT core with the streaming and banked NTT kernels for four combinations of transform size N, modulus Q, and width W. All designs compute the forward negacyclic NTT with bit-reversed output.

**Points:** 12. **Tool time:** about 4 hours, 1 hour with 12 jobs. The StreamNTT points need TAPA in `PATH` and the Python packages numpy and sympy.

| Row | Points | Source |
| --- | --- | --- |
| StreamNTT core | `streamntt-n<N>-q<Q>-w<W>` | [`baselines/streamntt`](../baselines/README.md#streamntt) |
| Streaming | `ntt-stream-n<N>-q<Q>-w<W>` | [`kernels/ntt_stream.cpp`](../../kernels/ntt_stream.cpp) |
| Banked | `ntt-banked-n<N>-q<Q>-w<W>` | [`kernels/ntt_banked.cpp`](../../kernels/ntt_banked.cpp) |

## Run

From the root of the repository, with Vitis in `PATH` ([setup](../README.md#setup-environment-est-time-10-mins-plus-vitis)):

```bash
sh artifact/table2/run.sh -j 12
```

Without TAPA, run our designs alone:

```bash
python3 artifact/scripts/run.py -j 8 'ntt-*'
```

To print the report again, or to compute it from the paper data without any run:

```bash
python3 artifact/table2/report.py
python3 artifact/table2/report.py --data paper
```

## Expected result

| Design         |     N |             Q |  W | f (MHz) |   L |   I | Mtransforms/s |    LUT |     FF | DSP | BRAM |
|----------------|------:|--------------:|---:|--------:|----:|----:|--------------:|-------:|-------:|----:|-----:|
| StreamNTT core |   256 |         7,681 | 32 |   335.2 |  88 |  12 |         27.93 | 30,805 | 24,656 | 128 |   27 |
| Streaming      |   256 |         7,681 | 32 |   322.9 | 113 |   8 |         40.36 | 23,881 | 29,674 | 128 |    0 |
| Banked         |   256 |         7,681 | 32 |   352.1 | 117 |   8 |         44.01 | 26,056 | 24,839 | 127 |    0 |
| StreamNTT core |   256 |     8,380,417 | 16 |   350.3 | 135 |  20 |         17.52 | 24,228 | 31,251 | 128 |   32 |
| Streaming      |   256 |     8,380,417 | 16 |   333.1 | 153 |  16 |         20.82 | 20,224 | 33,177 | 128 |    0 |
| Banked         |   256 |     8,380,417 | 16 |   328.7 | 173 |  16 |         20.54 | 25,136 | 34,506 | 125 |    0 |
| StreamNTT core | 1,024 |        12,289 | 16 |   350.0 | 282 |  68 |          5.15 | 22,457 | 24,038 |  80 |   40 |
| Streaming      | 1,024 |        12,289 | 16 |   395.9 | 339 |  64 |          6.19 | 17,748 | 21,535 |  80 |    0 |
| Banked         | 1,024 |        12,289 | 16 |   316.6 | 481 |  64 |          4.95 | 24,030 | 16,773 |  80 |    0 |
| StreamNTT core | 1,024 | 3,221,225,473 |  8 |   311.0 | 510 | 132 |          2.36 | 33,980 | 30,943 | 160 |   40 |
| Streaming      | 1,024 | 3,221,225,473 |  8 |   344.8 | 577 | 128 |          2.69 | 20,319 | 30,141 | 160 |   17 |
| Banked         | 1,024 | 3,221,225,473 |  8 |   359.8 | 875 | 128 |          2.81 | 19,005 | 21,472 | 160 |   92 |

StreamNTT leaves four idle cycles between transforms, so its interval is N/W + 4. W is twice StreamNTT's parameter BU.
