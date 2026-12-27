# Verification Rerun

We reran the complete flow (HLS, RTL simulation, placement, and routing) with the code of this repository and compared the results with the data in the paper. [`rerun.csv`](rerun.csv) has the results of all 94 design points: the 93 of the artifact and `fft-stream-n256-w64`, which the paper does not use (see below). The rerun finished on December 27, 2026. No point failed, and every design routed.

| Metric | Points | Result |
| --- | ---: | --- |
| Function | 94 | all pass |
| Latency and interval (cycles) | 94 | all identical to the paper |
| DSP | 93 | all identical |
| BRAM | 93 | 91 identical, 2 differ |
| LUT, FF | 93 | within 0.2% |
| Clock | 93 | 7.9% lower to 12.6% higher, median difference 0.3% |

For 44 of the 93 points, the clock, LUTs, and FFs are also identical to the paper. This includes all 18 Spiral cores and all points of Tables 3 and 4.

## Differences

* **BRAM:** two HP-FFT baselines in Figure 3 differ, `hpfft-n1024-w8` with 275 blocks instead of 277 and `hpfft-n1024-w16` with 408 instead of 404. Figure 3 does not plot the BRAM.
* **Clock:** three points differ by more than 10%, and all three are faster than in the paper: `fft-banked-n256-w32` (+10.8%), `streamntt-n256-q8380417-w16` (+11.6%), and `fht-iter-n8192-w8-raw` (+12.6%).
* **Routing:** `fft-stream-n256-w64` had 240,651 nets in conflict in the run for the paper and none here (241.0 MHz). The RTL of both runs is the same up to the names of modules and registers. [Figure 3](../figure3/README.md#expected-result) uses a different pipeline style for this size and explains why.

## Effect on the Statements in the Paper

The cycle counts are the same, and the resource comparisons change by at most 0.1 percentage points. Statements about throughput and latency in time move with the clock. These are all the numbers in the text that changed:

| Statement | Paper | Rerun |
| --- | ---: | ---: |
| N = 256: streaming FFT throughput over HP-FFT, up to | 7.38x | 7.64x |
| N = 256: streaming FFT latency reduction, up to | 2.59x | 2.54x |
| N = 256: banked FFT throughput over HP-FFT, up to | 6.31x | 6.48x |
| N = 1,024, W = 64: streaming FFT throughput (GSa/s) | 12.63 | 13.47 |
| N = 1,024: streaming FFT throughput over HP-FFT, up to | 2.60x | 2.52x |
| N = 1,024: streaming FFT latency reduction, up to | 4.12x | 4.06x |
| N = 1,024: banked FFT throughput over HP-FFT, up to | 2.89x | 2.68x |
| Streaming FFT throughput relative to Spiral | 0.64-0.94x | 0.68-0.93x |
| Streaming FFT latency in time vs. Spiral | -32.0 to +23.4% | -33.6 to +20.8% |
| Streaming FFT, LUTs saved over HP-FFT at W = 32 | 16.1% | 16.2% |
| Iterative FHT throughput over FlexLLM | 2.32-2.53x | 2.33-2.78x |
| Iterative FHT latency reduction | 2.32-2.53x | 2.34-2.78x |
| Iterative FHT throughput over FlexLLM, not normalized | 2.11-2.33x | 2.18-2.49x |
| Streaming NTT, highest throughput over StreamNTT | 1.45x | 1.44x |
| N = 1,024: streaming NTT throughput over StreamNTT, up to | 1.16x | 1.20x |
| Streaming NTT, added latency in time | 2.0-32.5% | 2.0-33.3% |
| Streaming NTT, throughput per LUT | 1.47-1.91x | 1.42-1.91x |
| Streaming NTT, throughput per FF | 1.17-1.29x | 1.12-1.34x |
| Streaming NTT, throughput per DSP | 1.14-1.45x | 1.14-1.44x |
| Banked NTT, throughput per LUT | 0.91-2.21x | 0.90-2.13x |

No comparison with HP-FFT, FlexLLM, or StreamNTT changed sides, in throughput or in latency. The order of two designs changed only where they were within 9% of each other:

* **Streaming vs. banked.** Both have the same interval, so the one with the higher clock has the higher throughput. In 9 of 19 pairs, this is not the same one as in the paper: the FFTs with N = 256 at W = 2 and 8 and with N = 1,024 at W = 4, 8, and 32, the three FHTs, and the NTT with Q = 8,380,417. One sentence of the paper depends on this order: for the NTT with Q = 8,380,417, banked was ahead of streaming in the paper (21.25 vs. 19.94 Mtransforms/s) and is slightly behind here (20.54 vs. 20.82).
* **Latency in time vs. Spiral.** At N = 256, banked at W = 8 and HP-FFT at W = 16 now have a lower latency than Spiral, by 0.7% and 1.8%. In the paper, their latency was higher by 1.8% and 1.5%.

## Reports

To see all reports with these results, use `--data rerun`:

```bash
python3 artifact/table1/report.py --data rerun
make -C artifact reports DATA=rerun
```
