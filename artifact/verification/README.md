# Verification Rerun

We reran the complete flow (HLS, RTL simulation, placement, and routing) with the code of this repository and compared the results with the data in the paper. [`rerun.csv`](rerun.csv) has the results.

**Status (late December 2026): the rerun is still in progress.** Of the 94 design points (the 93 of the artifact and the one that does not route, see [Figure 3](../figure3)), 85 have finished RTL simulation, and 68 of them have also finished placement and routing. No point has failed. Most of the missing points are the `W = 64` designs, which take the longest, and the `N = 1024` designs with a small `W`. This page and `rerun.csv` will be updated when they finish.

| Metric | Points | Result |
| --- | ---: | --- |
| Function | 85 | all pass |
| Latency and interval (cycles) | 85 | all identical to the paper |
| DSP | 68 | all identical |
| BRAM | 68 | 67 identical, 1 differs (see below) |
| LUT, FF | 68 | within 0.2% |
| Clock | 68 | 7.9% lower to 12.6% higher, median difference 0.8% |

For 30 of the 68 points, the clock, LUTs, and FFs are also identical to the paper.

* **BRAM:** `hpfft-n1024-w16`, a baseline in Figure 3, uses 408 blocks here and 404 in the paper. The clock is 3.6% higher. Figure 3 does not plot the BRAM.
* **Clock:** two points differ by more than 10%. `streamntt-n256-q8380417-w16` is 11.6% faster and `fht-iter-n8192-w8-raw` is 12.6% faster than in the paper.

To see the reports with these results, use `--data rerun`. Unfinished points are left blank:

```bash
python3 artifact/table1/report.py --data rerun
make -C artifact reports DATA=rerun
```
