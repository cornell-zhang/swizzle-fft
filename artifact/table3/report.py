#!/usr/bin/env python3
# Copyright SwizzleFFT authors.
# SPDX-License-Identifier: MIT
"""Table 3: radix-4 and radix-8 streaming FFTs vs. Spiral."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "scripts"))
from results import fmt, run, table  # noqa: E402

WIDTHS = (8, 16, 32)


def pair(r, w):
    return "fft-stream-n1024-w%d-r%d" % (w, r), "spiral-n1024-w%d-r%d" % (w, r)


def body(m):
    rows = []
    for r in (4, 8):
        for w in WIDTHS:
            ours, spiral = pair(r, w)

            def both(key, spec="{:,}"):
                return "%s / %s" % (fmt(m.get(ours, key), spec), fmt(m.get(spiral, key), spec))
            rows.append([r, w, both("latency"), both("gsamples", "{:.2f}"), both("dsp"),
                         fmt(m.ratio(ours, spiral, "lut"), "{:.2f}"), both("bram18")])
    return "Ours / Spiral:\n\n" + table(["Radix", "W", "Latency (cycles)", "Throughput (GSa/s)", "DSP",
                                         "LUT ratio", "BRAM"], rows, left=0)


if __name__ == "__main__":
    sys.exit(run("table3", "Table 3: radix-4/8 streaming FFT vs. Spiral, N = 1,024", body))
