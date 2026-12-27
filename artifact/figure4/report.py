#!/usr/bin/env python3
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Figure 4: FHTs at N = 8,192."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "scripts"))
from plots import BASELINE, BLUE, GREEN, OURS, performance_plot  # noqa: E402
from points import FHT_WIDTHS, fht_points  # noqa: E402
from results import fmt, run, span, table  # noqa: E402

LABELS = ("FlexLLM", "Iterative", "Streaming", "Banked")
FLEX, ITER, STREAM, BANKED = range(4)
STYLES = {"FlexLLM": BASELINE, "Iterative": (GREEN, "D", "-."), "Streaming": OURS, "Banked": (BLUE, "^", ":")}


def rows_of(m, names):
    return [[label, w, fmt(m.get(p, "gsamples"), "{:.3f}"), fmt(m.get(p, "latency_us"), "{:.2f}"),
             fmt(m.get(p, "latency")), fmt(m.get(p, "interval"), "{:g}"), fmt(m.get(p, "fmax_mhz"), "{:.1f}")] +
            [fmt(m.get(p, k)) for k in ("lut", "ff", "dsp", "bram18")] for label, w, p in names]


def body(m):
    header = ["Design", "W", "Throughput (GSa/s)", "Latency (us)", "L (cycles)", "I (cycles)", "f (MHz)",
              "LUT", "FF", "DSP", "BRAM"]
    normalized = [(l, w, p) for w in FHT_WIDTHS for l, p in zip(LABELS, fht_points(w))]
    raw = [(l, w, p + "-raw") for w in FHT_WIDTHS for l, p in list(zip(LABELS, fht_points(w)))[:2]]
    return "\n".join([table(header, rows_of(m, normalized)), "",
                      "Without normalization (not plotted, Section 5.2):", "", table(header, rows_of(m, raw))])


def plot(m, out):
    panels = []
    for title, designs, xticks in (("(a) Iterative", (FLEX, ITER), (.1, .2, .5, 1)),
                                   ("(b) Pipelined", (FLEX, STREAM, BANKED), (.1, .5, 2, 10))):
        curves = []
        for i in designs:
            points = [(w, m.get(fht_points(w)[i], "gsamples"), m.get(fht_points(w)[i], "latency_us"))
                      for w in FHT_WIDTHS if m.get(fht_points(w)[i], "gsamples")]
            text = {8: (-5, -8), 16: (-5, -8), 32: (-7, -5)} if i in (ITER, STREAM) else {}
            curves.append((LABELS[i], points, text))
        panels.append((title, curves, xticks, (3, 10, 30, 100), None, (1.8, 110)))
    return performance_plot(os.path.join(out, "figure4"), panels, STYLES)


def gain(design, key, raw=""):
    """Smallest and largest gain over FlexLLM."""
    def f(m):
        ratios = [m.ratio(fht_points(w)[design] + raw, fht_points(w)[FLEX] + raw, key) for w in FHT_WIDTHS]
        return span(ratios if key == "gsamples" else [1 / r for r in ratios])
    return f


CLAIMS = [
    ("Iterative throughput over FlexLLM", gain(ITER, "gsamples"), "{:.2f}-{:.2f}x", "2.32-2.53x"),
    ("Iterative latency reduction", gain(ITER, "latency_us"), "{:.2f}-{:.2f}x", "2.32-2.53x"),
    ("Iterative, most BRAM saved", lambda m: 100 * max(
        1 - m.ratio(fht_points(w)[ITER], fht_points(w)[FLEX], "bram18") for w in FHT_WIDTHS), "{:.1f}%", "28.9%"),
    ("Iterative throughput over FlexLLM, not normalized", gain(ITER, "gsamples", "-raw"), "{:.2f}-{:.2f}x",
     "2.11-2.33x"),
    ("Streaming throughput over FlexLLM, up to", lambda m: gain(STREAM, "gsamples")(m)[1], "{:.1f}x", "23.8x"),
    ("Streaming DSPs relative to FlexLLM", lambda m: max(
        m.ratio(fht_points(w)[STREAM], fht_points(w)[FLEX], "dsp") for w in FHT_WIDTHS), "{:.1f}x", "6.5x"),
]

if __name__ == "__main__":
    sys.exit(run("figure4", "Figure 4: FHTs at N = 8,192", body, CLAIMS, plot))
