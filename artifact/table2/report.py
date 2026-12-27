#!/usr/bin/env python3
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Table 2: NTT performance and resources per core."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "scripts"))
from points import NTT_CONFIGS  # noqa: E402
from results import fmt, run, span, table  # noqa: E402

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
    return table(["Design", "N", "Q", "W", "f (MHz)", "L", "II", "Mtransforms/s", "LUT", "FF", "DSP",
                  "BRAM"], rows)


def gains(design, resource=None):
    """Throughput, optionally per resource, relative to StreamNTT."""
    def f(m):
        values = []
        for config in NTT_CONFIGS:
            ours, base = name(design, config), name("streamntt", config)
            rate = m.ratio(ours, base, "mtransforms")
            values.append(rate if resource is None else rate / m.ratio(ours, base, resource))
        return span(values)
    return f


def savings(m):
    return 100 * max(1 - m.ratio(name("ntt-stream", c), name("streamntt", c), "lut") for c in NTT_CONFIGS)


def startup(m):
    return span(100 * (m.ratio(name("ntt-stream", c), name("streamntt", c), "latency_us") - 1)
                for c in NTT_CONFIGS)


CLAIMS = [
    ("Streaming, highest throughput over StreamNTT", lambda m: gains("ntt-stream")(m)[1], "{:.2f}x", "1.45x"),
    ("Streaming, added latency in time", startup, "{:.1f}-{:.1f}%", "2.0-32.5%"),
    ("Streaming, most LUTs saved", savings, "{:.1f}%", "40.2%"),
    ("Streaming, throughput per LUT", gains("ntt-stream", "lut"), "{:.2f}-{:.2f}x", "1.47-1.91x"),
    ("Streaming, throughput per FF", gains("ntt-stream", "ff"), "{:.2f}-{:.2f}x", "1.17-1.29x"),
    ("Streaming, throughput per DSP", gains("ntt-stream", "dsp"), "{:.2f}-{:.2f}x", "1.14-1.45x"),
    ("Banked, throughput per LUT", gains("ntt-banked", "lut"), "{:.2f}-{:.2f}x", "0.91-2.21x"),
]

if __name__ == "__main__":
    sys.exit(run("table2", "Table 2: NTT performance and resources per core", body, CLAIMS))
