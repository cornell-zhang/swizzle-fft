#!/usr/bin/env python3
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Figure 3: natural-order FFTs at N = 256 and 1,024 and W = 2 to 64."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), os.pardir, "scripts"))
from plots import BASELINE, BLUE, GREEN, OURS, performance_plot  # noqa: E402
from points import WIDTHS, fft_points  # noqa: E402
from results import fmt, run, span, table  # noqa: E402

LABELS = ("HP-FFT", "Spiral", "Streaming", "Banked")
HP, SPIRAL, STREAM, BANKED = range(4)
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
                text = {32: (-5, 12), 64: (9, 7)}
            curves.append((label, points, text))
        panels.append(("(%s) $N=%s$" % ("a" if n == 256 else "b", "{:,}".format(n)), curves, (.5, 1, 5, 20),
                       (.5, 1, 2, 5) if n == 256 else (1, 2, 5, 10, 20), (.375, 30),
                       (.28, 7) if n == 256 else (.50, 37)))
    return performance_plot(os.path.join(out, "figure3"), panels, STYLES)


def best(n, design, key):
    """Largest gain over HP-FFT across the widths."""
    def f(m):
        ratios = [m.ratio(fft_points(n, w)[design], fft_points(n, w)[HP], key) for w in WIDTHS]
        return max(ratios) if key == "gsamples" else 1 / min(ratios)
    return f


def rate(n, w, design):
    return lambda m: m.get(fft_points(n, w)[design], "gsamples")


def against_spiral(key, convert):
    return lambda m: span(convert(m.ratio(fft_points(n, w)[STREAM], fft_points(n, w)[SPIRAL], key))
                          for n in (256, 1024) for w in WIDTHS)


def extra_cycles(m):
    return span(m.get(fft_points(n, w)[HP], "interval") - n // w for n in (256, 1024) for w in WIDTHS)


CLAIMS = [
    ("N = 256, W = 64: streaming throughput (GSa/s)", rate(256, 64, STREAM), "{:.2f}", "18.28"),
    ("N = 256: streaming throughput over HP-FFT, up to", best(256, STREAM, "gsamples"), "{:.2f}x", "7.38x"),
    ("N = 256: streaming latency reduction, up to", best(256, STREAM, "latency_us"), "{:.2f}x", "2.59x"),
    ("N = 256: banked throughput over HP-FFT, up to", best(256, BANKED, "gsamples"), "{:.2f}x", "6.31x"),
    ("N = 1,024, W = 64: streaming throughput (GSa/s)", rate(1024, 64, STREAM), "{:.2f}", "12.63"),
    ("N = 1,024: streaming throughput over HP-FFT, up to", best(1024, STREAM, "gsamples"), "{:.2f}x", "2.60x"),
    ("N = 1,024: streaming latency reduction, up to", best(1024, STREAM, "latency_us"), "{:.2f}x", "4.12x"),
    ("N = 1,024: banked throughput over HP-FFT, up to", best(1024, BANKED, "gsamples"), "{:.2f}x", "2.89x"),
    ("HP-FFT: cycles added to I = N/W", extra_cycles, "{:g}-{:g}", "10-13.5"),
    ("Streaming throughput relative to Spiral", against_spiral("gsamples", lambda r: r), "{:.2f}-{:.2f}x",
     "0.64-0.94x"),
    ("Streaming latency cycles below Spiral", against_spiral("latency", lambda r: 100 * (1 - r)),
     "{:.1f}-{:.1f}%", "7.6-39.8%"),
    ("Streaming latency in time vs. Spiral", against_spiral("latency_us", lambda r: 100 * (r - 1)),
     "{:+.1f} to {:+.1f}%", "-32.0 to +23.4%"),
]

if __name__ == "__main__":
    sys.exit(run("figure3", "Figure 3: natural-order FFTs", body, CLAIMS, plot))
