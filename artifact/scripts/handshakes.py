# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Latency and interval of a kernel from a waveform (VCD) of its stream ports.

Cycles are rising edges of ap_clk. A handshake counts in the cycle whose edge
samples it, so signals are read with the values that were stable before the
edge. An input beat is in_read & in_empty_n, an output beat out_write &
out_full_n. Transform j completes with its last output beat. The statistics use
the first call, a back-to-back stream of transforms:

  latency    completion of transform 0 - first input beat
  interval   differences of consecutive completions, over the last 3/4 of them
"""
import re
import statistics

NAMES = {"clk": r"^ap_clk$",
         "in_read": r"^in(_r)?_read$", "in_empty_n": r"^in(_r)?_empty_n$", "in_data": r"^in(_r)?_dout$",
         "out_write": r"^out(_r)?_write$", "out_full_n": r"^out(_r)?_full_n$", "out_data": r"^out(_r)?_din$"}


def read_vcd(path):
    """Cycles of the input and output beats, and the data words on them (as bit strings)."""
    ids, value = {}, dict((k, "0") for k in NAMES)
    cycle = 0
    in_beats, out_beats, in_data, out_data = [], [], [], []
    with open(path) as f:
        for line in f:
            line = line.strip()
            if line.startswith("$var"):
                fields = line.split()
                for key, pattern in NAMES.items():
                    if key not in ids.values() and re.match(pattern, fields[4]):
                        ids[fields[3]] = key
            elif line.startswith("$enddefinitions"):
                break
        missing = [k for k in ("clk", "in_read", "in_empty_n", "out_write", "out_full_n")
                   if k not in ids.values()]
        if missing:
            raise RuntimeError("signals missing in %s: %s" % (path, ", ".join(missing)))
        clk = [code for code, key in ids.items() if key == "clk"][0]
        pending = {}
        for line in list_with_end(f):
            ch = line[0]
            if ch == "#":                                   # end of a group of changes
                if pending.get(clk) == "1" and value["clk"] == "0":
                    cycle += 1
                    if value["in_read"] == "1" and value["in_empty_n"] == "1":
                        in_beats.append(cycle)
                        in_data.append(value["in_data"])
                    if value["out_write"] == "1" and value["out_full_n"] == "1":
                        out_beats.append(cycle)
                        out_data.append(value["out_data"])
                for code, v in pending.items():
                    value[ids[code]] = v
                pending.clear()
            elif ch in "01xzXZ":
                code = line[1:].strip()
                if code in ids:
                    pending[code] = ch.lower()
            elif ch in "bB":
                v, code = line[1:].split()
                if code in ids:
                    pending[code] = v.lower()
    return in_beats, out_beats, in_data, out_data


def list_with_end(f):
    for line in f:
        if line.strip():
            yield line
    yield "#end"


def completion_stats(first_input, first_output, completions):
    """Latency and interval statistics from the completion cycles of the transforms."""
    res = {"transforms": len(completions), "first_output": first_output - first_input,
           "latency": completions[0] - first_input}
    diffs = [b - a for a, b in zip(completions, completions[1:])]
    tail = diffs[len(diffs) // 4:]
    if tail:
        mean = statistics.mean(tail)
        res.update({"interval": int(mean) if mean == int(mean) else round(mean, 3),
                    "interval_min": min(tail), "interval_max": max(tail)})
    return res


def timing(in_beats, out_beats, beats, transforms):
    completions = [out_beats[(j + 1) * beats - 1] for j in range(transforms)
                   if (j + 1) * beats - 1 < len(out_beats)]
    if not in_beats or not completions:
        raise RuntimeError("no completed transform in the waveform")
    return completion_stats(in_beats[0], out_beats[0], completions)
