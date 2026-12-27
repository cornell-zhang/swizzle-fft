#!/usr/bin/env python3
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Table 3: radix-4 and radix-8 streaming FFTs vs. Spiral."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "scripts"))
from results import fmt, run, span, table  # noqa: E402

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


def latency_gain(r):
    return lambda m: span(m.ratio(pair(r, w)[1], pair(r, w)[0], "latency") for w in WIDTHS)


def rate(r):
    return lambda m: span(m.ratio(pair(r, w)[0], pair(r, w)[1], "gsamples") for w in WIDTHS)


CLAIMS = [
    ("Radix-4, fewer latency cycles", latency_gain(4), "{:.2f}-{:.2f}x", "1.14-1.38x"),
    ("Radix-8, fewer latency cycles", latency_gain(8), "{:.2f}-{:.2f}x", "1.15-1.41x"),
    ("Radix-4, throughput relative to Spiral", rate(4), "{:.2f}-{:.2f}x", "0.85-0.93x"),
    ("Radix-8, throughput relative to Spiral", rate(8), "{:.2f}-{:.2f}x", "0.83-0.86x"),
    ("LUT ratio", lambda m: span(m.ratio(*pair(r, w), key="lut") for r in (4, 8) for w in WIDTHS),
     "{:.2f}-{:.2f}x", "1.16-1.20x"),
    ("BRAM at W = 32", lambda m: max(m.get(pair(r, 32)[0], "bram18") for r in (4, 8)), "{}", "0"),
]

if __name__ == "__main__":
    sys.exit(run("table3", "Table 3: radix-4/8 streaming FFT vs. Spiral, N = 1,024", body, CLAIMS))
