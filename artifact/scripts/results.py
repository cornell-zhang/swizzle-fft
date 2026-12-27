# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Loads measurements and writes the tables, comparisons, and claims of a report.

Every report takes the same argument, --data, with the source of its numbers:

  work    your runs under artifact/work (or $ARTIFACT_WORK)
  paper   the measurements behind the paper (paper.csv of the report)
  rerun   our rerun of this artifact (verification/rerun.csv)
  <path>  another work directory or CSV file with the same columns
"""
import argparse
import csv
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from points import EXPERIMENTS, POINTS  # noqa: E402

ARTIFACT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = os.environ.get("ARTIFACT_WORK", os.path.join(ARTIFACT, "work"))
RERUN = os.path.join(ARTIFACT, "verification", "rerun.csv")
FIELDS = ("point", "latency", "interval", "interval_min", "interval_max", "max_ii", "fmax_mhz",
          "wns_ns", "lut", "ff", "dsp", "bram18", "route_errors", "validation")


def number(text):
    value = float(text)
    return int(value) if value == int(value) else value


def read_csv(path):
    with open(path, newline="") as f:
        rows = {}
        for row in csv.DictReader(f):
            rows[row["point"]] = {k: (v if k in ("point", "validation") else number(v))
                                  for k, v in row.items() if v != ""}
        return rows


def read_work(path):
    rows = {}
    for name in POINTS:
        row = {"point": name}
        for step in ("rtl", "pnr"):
            result = os.path.join(path, name, step + ".json")
            if os.path.exists(result):
                with open(result) as f:
                    row.update({k: v for k, v in json.load(f).items() if k in FIELDS})
        if len(row) > 1:
            rows[name] = row
    return rows


def write_csv(path, rows):
    with open(path, "w", newline="") as f:
        out = csv.writer(f, lineterminator="\n")
        out.writerow(FIELDS)
        for name in POINTS:
            if name in rows:
                out.writerow([rows[name].get(k, "") for k in FIELDS])


class Measurements(object):
    """Rows of one source. Missing values read as None."""

    def __init__(self, rows, label):
        self.rows, self.label = rows, label

    def get(self, name, key):
        row = self.rows.get(name, {})
        n = POINTS[name]["n"]
        if key in ("latency_us", "mtransforms", "gsamples") and row.get("route_errors"):
            return None                 # a design with routing conflicts has no clock frequency
        try:
            if key == "latency_us":
                return row["latency"] / float(row["fmax_mhz"])
            if key == "mtransforms":
                return float(row["fmax_mhz"]) / row["interval"]
            if key == "gsamples":
                return n * float(row["fmax_mhz"]) / row["interval"] / 1000
        except KeyError:
            return None
        return row.get(key)

    def ratio(self, a, b, key):
        x, y = self.get(a, key), self.get(b, key)
        return None if x is None or y is None else x / float(y)


# ------------------------------------------------------------------ formatting

def fmt(value, spec="{:,}"):
    return "--" if value is None else spec.format(value)


def table(header, rows, left=1):
    """Markdown table, aligned so that it also reads well in a terminal."""
    cells = [[str(c) for c in row] for row in [header] + rows]
    width = [max(len(r[i]) for r in cells) for i in range(len(header))]
    lines = ["| " + " | ".join(c.ljust(w) if i < left else c.rjust(w)
                               for i, (c, w) in enumerate(zip(r, width))) + " |" for r in cells]
    rule = "|" + "|".join("-" * (w + 1) + ("-" if i < left else ":") for i, w in enumerate(width)) + "|"
    return "\n".join([lines[0], rule] + lines[1:])


# ------------------------------------------------------------------ comparison

# Expected agreement of a rerun with the paper (artifact/README.md, Expected variation).
EXACT = ("latency", "interval", "dsp", "bram18")
TOLERANCE = {"lut": 0.01, "ff": 0.01, "fmax_mhz": 0.15}


def compare(ours, paper, names):
    """Differences to the paper per point, and the number of points within the tolerances."""
    rows, good, measured = [], 0, 0
    for name in names:
        if name not in ours.rows or name not in paper.rows:
            rows.append([name] + ["not measured"] + [""] * 7)
            continue
        cells, ok, complete = [], True, True
        for key in EXACT + tuple(TOLERANCE):
            a, b = ours.get(name, key), paper.get(name, key)
            if a is None or b is None:
                cells.append("--")
                complete = False
            elif a == b:
                cells.append("=")
            elif key in EXACT:
                cells.append("%s, paper %s" % (fmt(a), fmt(b)))
                ok = False
            else:
                change = a / float(b) - 1
                cells.append("%+.1f%%" % (100 * change))
                ok = ok and abs(change) <= TOLERANCE[key]
        if ours.get(name, "route_errors"):
            ok = bool(paper.get(name, "route_errors"))
        measured += complete
        good += ok and complete
        rows.append([name] + cells + ["yes" if ok and complete else "no" if not ok else "partial"])
    text = table(["Point", "Latency", "Interval", "DSP", "BRAM", "LUT", "FF", "Clock", "Within"], rows)
    return text, good, measured


def claims(ours, paper, items):
    """items: (statement, function of the measurements, format of the result, printed value)."""
    def value(source, function, spec):
        try:
            v = function(source)
            if isinstance(v, (tuple, list)):
                return "--" if None in v else spec.format(*v)
            return fmt(v, spec)
        except (KeyError, TypeError, ValueError):
            return "--"
    rows = []
    stale = []
    for text, function, spec, printed in items:
        check = value(paper, function, spec)
        if check != printed:
            stale.append("%s: paper data gives %s, the paper prints %s" % (text, check, printed))
        rows.append([text, printed, value(ours, function, spec)])
    return table(["Statement in the paper", "Paper", "Here"], rows), stale


def span(values):
    """Smallest and largest value, or None if one is missing."""
    values = list(values)
    return (None, None) if None in values else (min(values), max(values))


# --------------------------------------------------------------------- reports

def run(item, title, body, claim_items=(), figure=None):
    """Writes and prints the report of one table or figure."""
    ap = argparse.ArgumentParser(description=title)
    ap.add_argument("--data", default="work", help="work (default), paper, rerun, or a path")
    ap.add_argument("--out", help="output directory (default <item>/out)")
    args = ap.parse_args()
    here = os.path.join(ARTIFACT, item)
    paper = Measurements(read_csv(os.path.join(here, "paper.csv")), "paper")
    source = {"work": WORK, "paper": os.path.join(here, "paper.csv"), "rerun": RERUN}.get(args.data, args.data)
    if not os.path.exists(source):
        sys.exit("no measurements at %s. Run %s/run.sh first, or use --data paper." % (source, item))
    rows = read_work(source) if os.path.isdir(source) else read_csv(source)
    names = EXPERIMENTS[item]
    ours = Measurements(rows, args.data)
    if not any(n in rows for n in names):
        sys.exit("no measurements of %s at %s. Run %s/run.sh first, or use --data paper." % (
            item, source, item))
    out = args.out or os.path.join(here, "out")
    if not os.path.isdir(out):
        os.makedirs(out)

    text = ["# %s" % title, "", "Data: %s" % args.data, "", body(ours)]
    failed = 0
    if claim_items:
        claim_table, stale = claims(ours, paper, claim_items)
        text += ["", "## Statements in the text", "", claim_table]
        if args.data == "paper":
            failed = len(stale)
            text += ["", "\n".join(stale) if stale else
                     "All %d statements follow from the paper data." % len(claim_items)]
    if args.data != "paper":
        comparison, good, measured = compare(ours, paper, names)
        text += ["", "## Differences to the paper", "",
                 "= is an exact match. Cycles, DSP, and BRAM should match exactly, LUT and FF within "
                 "%d%%, and the clock within %d%%." % (100 * TOLERANCE["lut"], 100 * TOLERANCE["fmax_mhz"]),
                 "", comparison, "", "%d of %d points complete, %d within these bounds." % (
                     measured, len(names), good)]
    text = "\n".join(text) + "\n"
    with open(os.path.join(out, "report.md"), "w") as f:
        f.write(text)
    print(text)
    if figure:
        try:
            path = figure(ours, out)
            print("Plot: %s" % os.path.relpath(path))
        except ImportError:
            print("Plot skipped: matplotlib is not installed (pip install -r artifact/requirements.txt)")
    return 1 if failed else 0
