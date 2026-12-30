# Verification

We ran the complete flow (HLS, RTL simulation, placement, and routing) twice for all 94 design points: the 93 of the artifact and `fft-stream-n256-w64`, which the paper does not use (see [Figure 3](../figure3/README.md#expected-result)).

* [`rerun.csv`](rerun.csv) is the run with the code of this repository, finished on December 27, 2026. **The paper reports this run**, and the `paper.csv` files of the tables and figures are taken from it.
* [`earlier_run.csv`](earlier_run.csv) is an earlier run from the development of the library.

The difference between the two shows how much a new run can vary. The earlier run compared with the paper:

| Metric | Points | Difference |
| --- | ---: | --- |
| Function | 94 | all pass in both runs |
| Latency and interval (cycles) | 94 | all identical |
| DSP | 94 | all identical |
| BRAM | 93 | 91 identical, 2 differ |
| LUT, FF | 93 | within 0.2% |
| Clock | 93 | 11.2% lower to 8.5% higher, median difference 0.6% |

* **BRAM:** two HP-FFT baselines differ, `hpfft-n1024-w8` (277 blocks, 275 in the paper) and `hpfft-n1024-w16` (404 blocks, 408 in the paper).
* **Clock:** two points differ by more than 10%, `fht-iter-n8192-w8-raw` (-11.2%) and `streamntt-n256-q8380417-w16` (-10.4%).
* **Streaming vs. banked:** both have the same interval, so the one with the higher clock has the higher throughput. The two are close, and in 9 of 19 pairs the order was the other way around. No comparison with HP-FFT, FlexLLM, or StreamNTT changed sides.
* **Routing:** `fft-stream-n256-w64` was left with 240,651 nets in conflict in the earlier run and routed without conflicts in the other. It is not in the last three rows of the table.

To compare the earlier run with the paper point by point, use `--data earlier`:

```bash
python3 artifact/table1/report.py --data earlier
make -C artifact reports DATA=earlier
```
