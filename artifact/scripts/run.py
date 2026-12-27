#!/usr/bin/env python3
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Runs the design points of an experiment.

usage: run.py [-j JOBS] [--steps rtl,pnr] [--work DIR] [--list] <target>...

A target is an experiment (table1, table2, table3, table4, figure3, figure4), a
point name with optional wildcards ('fft-stream-n256-*'), or all. Points that
several experiments share run once. Finished steps are skipped, so the command
can be repeated after an interruption or a failure. A failed step runs again.

Needs vitis_hls, vivado, and xsim of version 2023.2 in PATH, and tapa for the
StreamNTT baseline.
"""
import argparse
import concurrent.futures
import fnmatch
import os
import shutil
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import flows  # noqa: E402
from points import EXPERIMENTS, POINTS  # noqa: E402

DEFAULT_WORK = os.path.join(flows.ARTIFACT, "work")


def select(targets):
    names = []
    for target in targets:
        if target == "all":
            found = [p for e in EXPERIMENTS.values() for p in e]
        elif target in EXPERIMENTS:
            found = EXPERIMENTS[target]
        else:
            found = fnmatch.filter(POINTS, target)
        if not found:
            sys.exit("unknown target %s (see --list)" % target)
        for p in found:
            if p not in names:
                names.append(p)
    return names


def memory_gb(field):
    try:
        with open("/proc/meminfo") as f:
            for line in f:
                if line.startswith(field + ":"):
                    return int(line.split()[1]) / 1048576.0
    except OSError:
        pass
    return 0


class Memory(object):
    """Starts a job only while the estimated peaks of all running jobs fit."""

    def __init__(self):
        self.free = 0.9 * memory_gb("MemAvailable") or float("inf")
        self.running = 0
        self.changed = threading.Condition()

    def acquire(self, gb):
        with self.changed:
            while self.running and gb > self.free:
                self.changed.wait()
            self.free -= gb
            self.running += 1

    def release(self, gb):
        with self.changed:
            self.free += gb
            self.running -= 1
            self.changed.notify_all()


def peak_gb(point, step):
    """Peak memory with some margin (measured: 29 GB for place and route at W = 64)."""
    large, medium, small = ((36, 24, 12) if step == "pnr" else (24, 16, 8))
    return large if point["w"] >= 64 else medium if point["w"] == 32 else small


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("targets", nargs="*", metavar="target")
    ap.add_argument("-j", "--jobs", type=int, default=1, help="points that run in parallel (default 1)")
    ap.add_argument("--steps", default="rtl,pnr", help="rtl (generate, simulate), pnr (place and route)")
    ap.add_argument("--work", default=os.environ.get("ARTIFACT_WORK", DEFAULT_WORK),
                    help="output directory (default artifact/work, or $ARTIFACT_WORK)")
    ap.add_argument("--list", action="store_true", help="list the selected points and their state")
    args = ap.parse_args()
    steps = args.steps.split(",")
    if not set(steps) <= {"rtl", "pnr"} or not steps:
        ap.error("--steps takes rtl, pnr, or rtl,pnr")
    names = select(args.targets or (["all"] if args.list else ap.error("no target given")))
    work = os.path.abspath(args.work)

    if args.list:
        for name in names:
            state = " ".join("%s:%s" % (s, "done" if os.path.exists(os.path.join(work, name, s + ".json"))
                                        else "-") for s in ("rtl", "pnr"))
            used = [e for e, p in EXPERIMENTS.items() if name in p]
            print("%-36s %-18s %s" % (name, state, ", ".join(used)))
        print("%d points" % len(names))
        return 0

    flowset = set(POINTS[n]["flow"] for n in names)
    tools = {"vivado", "xsim"} | ({"vitis_hls"} if flowset - {"spiral"} else set()) \
        | ({"tapa"} if "streamntt" in flowset else set())
    missing = sorted(t for t in tools if not shutil.which(t))
    if missing:
        sys.exit("not in PATH: %s. Source settings64.sh of Vitis 2023.2 first "
                 "(artifact/README.md, Setup)." % ", ".join(missing))
    if "streamntt" in flowset:
        try:
            import numpy, sympy  # noqa: E401,F401
        except ImportError:
            sys.exit("StreamNTT needs numpy and sympy: pip install -r artifact/requirements.txt")
    for flow in sorted(flowset - {"swizzle", "spiral"}):
        if not os.path.isdir(os.path.join(flows.BASELINES, flow, "upstream")):
            sys.exit("the %s sources are missing: run sh artifact/baselines/fetch.sh" % flow)

    memory, lock, start = Memory(), threading.Lock(), time.time()
    failed = []

    def log(text):
        with lock:
            print("[%6.1f min] %s" % ((time.time() - start) / 60, text))
            sys.stdout.flush()

    def job(name):
        point, d = POINTS[name], os.path.join(work, name)
        if not os.path.isdir(d):
            os.makedirs(d)
        try:
            rtl = None
            for s in steps:
                gb = peak_gb(point, s)
                done = os.path.exists(os.path.join(d, s + ".json"))
                if s == "pnr" and rtl is None and not os.path.exists(os.path.join(d, "rtl.json")):
                    raise flows.FlowError("no RTL yet, run the rtl step first")
                memory.acquire(gb)
                try:
                    if not done:
                        log("%-36s %s started" % (name, s))
                    if s == "rtl":
                        rtl = flows.rtl_step(point, d)
                        text = "latency %s, interval %s cycles, function %s" % (
                            rtl["latency"], rtl["interval"], rtl["validation"])
                        if rtl["validation"] != "pass":
                            raise flows.FlowError("wrong results in RTL simulation")
                    else:
                        rtl = rtl or flows.rtl_step(point, d)
                        res = flows.pnr_step(point, d, rtl)
                        text = "%s MHz, %d LUT, %d FF, %d DSP, %d BRAM18%s" % (
                            res["fmax_mhz"], res["lut"], res["ff"], res["dsp"], res["bram18"],
                            ", %d ROUTING ERRORS" % res["route_errors"] if res["route_errors"] else "")
                finally:
                    memory.release(gb)
                log("%-36s %s %s: %s" % (name, s, "already done" if done else "done", text))
        except flows.FlowError as e:
            failed.append(name)
            log("%-36s FAILED: %s" % (name, e))
        except Exception as e:                      # a bug or a full disk must not hide in a thread
            failed.append(name)
            log("%-36s FAILED: %s: %s" % (name, type(e).__name__, e))

    log("%d points in %s, %d at a time" % (len(names), work, args.jobs))
    # The widest designs take longest, so they start first.
    names.sort(key=lambda n: -POINTS[n]["n"] * POINTS[n]["w"])
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
        list(pool.map(job, names))
    log("%d points finished, %d failed%s" % (len(names) - len(failed), len(failed),
                                             ": " + " ".join(failed) if failed else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
