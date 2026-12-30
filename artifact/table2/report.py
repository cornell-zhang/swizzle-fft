#!/usr/bin/env python3
# Copyright SwizzleFFT authors.
# SPDX-License-Identifier: MIT
"""Table 2: NTT performance and resources per core."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "scripts"))
from points import NTT_CONFIGS  # noqa: E402
from results import fmt, run, table  # noqa: E402

DESIGNS = (("StreamNTT core", "streamntt"), ("Streaming", "ntt-stream"), ("Banked", "ntt-banked"))


def name(design, config):
    return "%s-n%d-q%d-w%d" % ((design,) + config)


def body(m):
    rows = []
    for config in NTT_CONFIGS:
        for label, design in DESIGNS:
            p = name(design, config)
            rows.append([label] + ["{:,}".format(v) for v in config] +
                        [fmt(m.get(p, "fmax_mhz"), "{:.1f}"), fmt(m.get(p, "latency")),
                         fmt(m.get(p, "interval"), "{:g}"), fmt(m.get(p, "mtransforms"), "{:.2f}")] +
                        [fmt(m.get(p, k)) for k in ("lut", "ff", "dsp", "bram18")])
    return table(["Design", "N", "Q", "W", "f (MHz)", "L", "I", "Mtransforms/s", "LUT", "FF", "DSP",
                  "BRAM"], rows)


if __name__ == "__main__":
    sys.exit(run("table2", "Table 2: NTT performance and resources per core", body))
