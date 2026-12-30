#!/usr/bin/env python3
# Copyright SwizzleFFT authors.
# SPDX-License-Identifier: MIT
"""Figure 3: natural-order FFTs at N = 256 and 1,024 and W = 2 to 64."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "scripts"))
from plots import BASELINE, BLUE, GREEN, OURS, performance_plot  # noqa: E402
from points import WIDTHS, fft_points  # noqa: E402
from results import fmt, run, table  # noqa: E402

LABELS = ("HP-FFT", "Spiral", "Streaming", "Banked")
STYLES = {"HP-FFT": BASELINE, "Spiral": (BLUE, "D", ":"), "Streaming": OURS, "Banked": (GREEN, "^", "-.")}


def body(m):
    rows = []
    for n in (256, 1024):
        for w in WIDTHS:
            for label, p in zip(LABELS, fft_points(n, w)):
                rows.append([label, "{:,}".format(n), w, fmt(m.get(p, "gsamples"), "{:.2f}"),
                             fmt(m.get(p, "latency_us"), "{:.3f}"), fmt(m.get(p, "latency")),
                             fmt(m.get(p, "interval"), "{:g}"), fmt(m.get(p, "fmax_mhz"), "{:.1f}")])
    return table(["Design", "N", "W", "Throughput (GSa/s)", "Latency (us)", "L (cycles)", "I (cycles)",
                  "f (MHz)"], rows)


def plot(m, out):
    panels = []
    for n in (256, 1024):
        curves = []
        for i, label in enumerate(LABELS):
            points = []
            for w in WIDTHS:
                p = fft_points(n, w)[i]
                if m.get(p, "gsamples") and m.get(p, "latency_us"):
                    points.append((w, m.get(p, "gsamples"), m.get(p, "latency_us")))
            text = {}
            if label == "Streaming":
                text = dict((w, (-5, -8)) for w in WIDTHS)
                text.update({64: (0, -7)} if n == 256 else {32: (-4, -8), 64: (6, -7)})
            elif label == "Banked":
                text = {64: (9, 9)}
            elif label == "HP-FFT" and n == 1024:
                text = {32: (-5, 20), 64: (12, 10)}
            curves.append((label, points, text))
        panels.append(("(%s) $N=%s$" % ("a" if n == 256 else "b", "{:,}".format(n)), curves, (.5, 1, 5, 20),
                       (.5, 1, 2, 5) if n == 256 else (1, 2, 5, 10, 20), (.375, 30),
                       (.28, 7) if n == 256 else (.50, 37)))
    return performance_plot(os.path.join(out, "figure3"), panels, STYLES)


if __name__ == "__main__":
    sys.exit(run("figure3", "Figure 3: natural-order FFTs", body, plot))
