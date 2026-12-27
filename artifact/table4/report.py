#!/usr/bin/env python3
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Table 4: ablation of the radix-2 FFT at N = 1,024 and W = 64."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "scripts"))
from results import fmt, run, table  # noqa: E402

BANKED, STREAM = "fft-banked-n1024-w64", "fft-stream-n1024-w64"
NO_OVERLAP, RUNTIME, CYCLIC = (BANKED + "-" + v for v in ("nooverlap", "runtimewrite", "cyclic"))
ROWS = (("Ours, Banked", BANKED), ("Ours, Streaming", STREAM), ("No overlap", NO_OVERLAP),
        ("Runtime writes", RUNTIME), ("Cyclic, HLS default", CYCLIC))


def body(m):
    return table(["Variant", "II", "I", "L", "Throughput (GSa/s)", "LUT", "FF"], [
        [label, fmt(m.get(p, "max_ii")), fmt(m.get(p, "interval"), "{:.0f}"), fmt(m.get(p, "latency")),
         fmt(m.get(p, "gsamples"), "{:.2f}"), fmt(m.get(p, "lut")), fmt(m.get(p, "ff"))]
        for label, p in ROWS])


def change(point, key):
    return lambda m: 100 * (m.ratio(point, BANKED, key) - 1)


CLAIMS = [
    ("No overlap, latency", change(NO_OVERLAP, "latency"), "{:+.0f}%", "+24%"),
    ("Runtime writes, throughput", change(RUNTIME, "gsamples"), "{:+.0f}%", "-56%"),
    ("Runtime writes, latency", change(RUNTIME, "latency"), "{:+.0f}%", "+42%"),
    ("Cyclic, latency", change(CYCLIC, "latency"), "{:+.0f}%", "+31%"),
    ("Cyclic, throughput", change(CYCLIC, "gsamples"), "{:+.0f}%", "-19%"),
    ("Cyclic, LUT", change(CYCLIC, "lut"), "{:+.0f}%", "+14%"),
    ("Cyclic, FF", change(CYCLIC, "ff"), "{:+.0f}%", "+49%"),
    ("Streaming, latency", change(STREAM, "latency"), "{:+.0f}%", "-23%"),
    ("Streaming, throughput", change(STREAM, "gsamples"), "{:+.0f}%", "-6%"),
]

if __name__ == "__main__":
    sys.exit(run("table4", "Table 4: ablation of the radix-2 FFT, N = 1,024, W = 64", body, CLAIMS))
