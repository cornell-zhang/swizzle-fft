#!/usr/bin/env python3
# Copyright SwizzleFFT authors.
# SPDX-License-Identifier: MIT
"""Table 1: FFT and normalized FHT at W = 32."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "scripts"))
from points import fft_points, fht_points  # noqa: E402
from results import fmt, run, table  # noqa: E402

GROUPS = (("FFT, N = 1,024, W = 32", ("HP-FFT", "Spiral", "Streaming", "Banked"), fft_points(1024, 32)),
          ("FHT, N = 8,192, W = 32", ("FlexLLM", "Iterative", "Streaming", "Banked"), fht_points(32)))


def body(m):
    text = []
    for title, labels, names in GROUPS:
        rows = [[label, fmt(m.get(p, "fmax_mhz"), "{:.1f}"), fmt(m.get(p, "interval"), "{:g}"),
                 fmt(m.get(p, "latency_us"), "{:.2f}"), fmt(m.get(p, "gsamples"), "{:.2f}")] +
                [fmt(m.get(p, k)) for k in ("lut", "ff", "dsp", "bram18")]
                for label, p in zip(labels, names)]
        text += ["**%s**" % title, "", table(
            ["Design", "f (MHz)", "I", "Latency (us)", "Throughput (GSa/s)", "LUT", "FF", "DSP",
             "BRAM"], rows), ""]
    return "\n".join(text).rstrip()


if __name__ == "__main__":
    sys.exit(run("table1", "Table 1: FFT and normalized FHT at W = 32", body))
