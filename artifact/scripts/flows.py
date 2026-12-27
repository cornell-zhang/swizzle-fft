# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""The two steps of every design point.

  rtl   generate the RTL, check its function in RTL simulation, and measure its
        latency and interval (rtl.json)
  pnr   place and route it out of context with Vivado (pnr.json)

Both write into the directory of the point. A step whose JSON file exists is
done. A failed step raises FlowError, which names the log file to read.
"""
import cmath
import glob
import json
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import time
import xml.etree.ElementTree as ET

import handshakes
from points import log2

SCRIPTS = os.path.dirname(os.path.abspath(__file__))
ARTIFACT = os.path.dirname(SCRIPTS)
ROOT = os.path.dirname(ARTIFACT)
BASELINES = os.path.join(ARTIFACT, "baselines")
PART = "xcu280-fsvh2892-2L-e"
CLOCK = 3.333


class FlowError(Exception):
    pass


def run(cmd, cwd, log, env=None, ok=None, timeout=24 * 3600):
    """Runs a command with its output in <cwd>/<log>. ok is an optional success test."""
    path = os.path.join(cwd, log)
    full = dict(os.environ, **dict((k, str(v)) for k, v in (env or {}).items()))
    with open(path, "w") as out:
        try:
            rc = subprocess.call(cmd, cwd=cwd, env=full, stdout=out, stderr=subprocess.STDOUT,
                                 stdin=subprocess.DEVNULL, timeout=timeout)
        except subprocess.TimeoutExpired:
            raise FlowError("timeout, see %s" % path)
        except OSError as e:
            raise FlowError("cannot run %s: %s" % (cmd[0], e))
    if rc != 0 if ok is None else not ok():
        raise FlowError("%s failed (exit code %d), see %s" % (cmd[0], rc, path))


def write(path, text):
    with open(path, "w") as f:
        f.write(text)


def fresh(path):
    """An empty directory for generated files."""
    if os.path.isdir(path):
        shutil.rmtree(path)
    os.makedirs(path)
    return path


# ------------------------------------------------------------- reference model

def fft(x):
    """Forward DFT in double precision (radix 2, recursive)."""
    n = len(x)
    if n == 1:
        return x
    even, odd = fft(x[0::2]), fft(x[1::2])
    t = [cmath.exp(-2j * cmath.pi * k / n) * odd[k] for k in range(n // 2)]
    return [e + o for e, o in zip(even, t)] + [e - o for e, o in zip(even, t)]


def to_float(word):
    return struct.unpack("<f", struct.pack("<I", word))[0]


def fft_error(x, y):
    """Largest absolute error of the transforms y of x, and the largest reference value."""
    error = scale = 0.0
    for a, b in zip(x, y):
        ref = fft(a)
        error = max(error, max(abs(u - v) for u, v in zip(b, ref)))
        scale = max(scale, max(abs(v) for v in ref))
    return error, scale


# ------------------------------------------------- Vitis HLS kernels with FIFOs

def handshake_vcd(sim, top, ports, vcd, stop=""):
    """Tcl for xsim that records the given ports of the design under test."""
    scope = "/apatb_%s_top/AESL_inst_%s" % (top, top)
    return "open_vcd %s\n%s\n%s\nclose_vcd\nquit\n" % (
        vcd, "\n".join("log_vcd %s/%s" % (scope, p) for p in ports), stop or "run all")


def xsim(sim, top, tcl, log):
    """Runs the snapshot of cosim_design again with the Tcl script tcl."""
    run(["xsim", "--noieeewarnings", top, "-tclbatch", tcl], sim, log, ok=lambda: True)


def hls_report(solution):
    """Largest loop II and cosimulation status of a Vitis HLS solution."""
    res = {}
    iis = []
    with open(os.path.join(solution, "syn", "report", "csynth.rpt")) as f:
        for line in f:
            cells = [c.strip() for c in line.split("|")]
            if len(cells) > 9 and cells[1].startswith("o ") and cells[9].startswith("yes") \
                    and cells[7].isdigit():
                iis.append(int(cells[7]))
    if iis:
        res["max_ii"] = max(iis)
    root = ET.parse(os.path.join(solution, "syn", "report", "csynth.xml")).getroot()
    version = root.find(".//ReportVersion/Version")
    if version is not None:
        res["hls_version"] = version.text
    for path in glob.glob(os.path.join(solution, "sim", "report", "*_cosim.rpt")):
        with open(path) as f:
            for line in f:
                cells = [c.strip() for c in line.split("|")]
                if len(cells) > 2 and cells[1] == "Verilog":
                    res["cosim"] = cells[2]
    return res


def hls_stream_kernel(d, tcl, env, top, beats, transforms):
    """C simulation, synthesis, cosimulation, and handshake timing of a stream kernel."""
    fresh(os.path.join(d, "hls"))
    d = os.path.join(d, "hls")
    run(["vitis_hls", "-f", tcl], d, "hls.log", dict(env, PRJ="prj", COSIM=1))
    solution = os.path.join(d, "prj", "sol1")
    res = hls_report(solution)
    if res.get("cosim") != "Pass":
        raise FlowError("RTL cosimulation: %s, see %s/hls.log" % (res.get("cosim"), d))
    sim = os.path.join(solution, "sim", "verilog")
    ports = ["ap_clk", "in_r_empty_n", "in_r_read", "out_r_full_n", "out_r_write"]
    vcd = os.path.join(sim, "events.vcd")
    write(os.path.join(sim, "events.tcl"), handshake_vcd(sim, top, ports, "events.vcd"))
    xsim(sim, top, "events.tcl", "events.log")
    if not os.path.exists(vcd) or not os.path.getsize(vcd):
        # the snapshot has no trace information: elaborate it again with it
        elaborate = xelab_command(sim).replace(" -s %s" % top, " -debug typical -s %s_dbg" % top, 1)
        run(["bash", "-c", elaborate], sim, "events_xelab.log")
        xsim(sim, top + "_dbg", "events.tcl", "events.log")
    in_beats, out_beats, _, _ = handshakes.read_vcd(vcd)
    os.remove(vcd)
    res.update(handshakes.timing(in_beats, out_beats, beats, transforms))
    res.update(validation="pass", rtl=os.path.join("hls", "prj", "sol1", "syn", "verilog"), top=top)
    return res


def xelab_command(sim):
    with open(os.path.join(sim, "run_xsim.sh")) as f:
        for line in f:
            if "xelab" in line:
                return line.strip()
    raise FlowError("no xelab command in %s/run_xsim.sh" % sim)


def swizzle_rtl(p, d):
    batch = p.get("batch", 32)
    env = {"KERNEL": p["kernel"], "LOG2N": log2(p["n"]), "LOG2W": log2(p["w"]), "BATCH": batch,
           "PART": PART, "CLOCK": CLOCK}
    for key in ("radix", "natural", "q", "normalize", "addsub", "fmul", "style"):
        env[key.upper()] = p.get(key, "")
    env["SRC"] = env["EXTRA_CFLAGS"] = ""
    if "ablation" in p:
        table4 = os.path.join(ARTIFACT, "table4")
        env["SRC"] = os.path.join(table4, "fft_banked_ablation.cpp")
        env["EXTRA_CFLAGS"] = "-I%s -DSWZ_ABLATION=%s" % (table4, p["ablation"])
    return hls_stream_kernel(d, os.path.join(ROOT, "scripts", "run_hls.tcl"), env, p["kernel"],
                             p["n"] // p["w"], batch)


def flexllm_rtl(p, d):
    base = os.path.join(BASELINES, "flexllm")
    env = {"KERNEL": "dec", "LOG2N": log2(p["n"]), "PAR": p["w"], "TRANSFORMS": p["batch"],
           "SCALE": "" if p["normalize"] else "1.0", "PART": PART, "CLOCK": CLOCK}
    return hls_stream_kernel(d, os.path.join(base, "run_hls.tcl"), env, "flexllm_dec_fht",
                             p["n"] // p["w"], p["batch"])


# --------------------------------------------------------------------- HP-FFT

def hpfft_rtl(p, d, transforms=33):
    base = os.path.join(BASELINES, "hpfft")
    n, w, uf = p["n"], p["w"], p["w"] // 2
    beats = n // w
    d = fresh(os.path.join(d, "hls"))
    run([sys.executable, os.path.join(base, "make_variant.py"), str(n), str(uf), d], d, "variant.log")
    shutil.copy(os.path.join(base, "testbench.cpp"), d)
    solution = os.path.join(d, "build", "FFT_300MHz")
    sim = os.path.join(solution, "sim", "verilog")
    run(["vitis_hls", "-f", os.path.join(base, "run_hls.tcl")], d, "hls.log",
        ok=lambda: os.path.exists(os.path.join(sim, "run_xsim.sh")))
    run(["bash", "-c", xelab_command(sim)], sim, "events_xelab.log")
    with open(os.path.join(solution, "FFT_300MHz_data.json")) as f:
        metrics = json.load(f)["ModuleInfo"]["Metrics"]["FFT_TOP"]["Latency"]

    def largest(key):
        return max([int(v) for v in re.findall(r"\d+", str(metrics[key] or ""))] or [0])
    # The last transform never signals ap_done (see run_hls.tcl), so the
    # simulation runs until all others have, plus one latency, within a bound.
    latency, interval = largest("LatencyWorst"), largest("PipelineII")
    drain = latency * 10 + 5000
    bound = (latency + (transforms + 2) * interval) * 10 + 20000
    write(os.path.join(sim, "events.tcl"), """open_vcd events.vcd
log_vcd [get_objects -filter {type == in_port || type == out_port || type == inout_port || type == port} /apatb_FFT_TOP_top/AESL_inst_FFT_TOP/*]
set t 0
set done 0
while {$t < %d && $done < %d} {
  run 2000 ns
  incr t 2000
  catch { set done [get_value -radix unsigned /apatb_FFT_TOP_top/done_cnt] }
}
run %d ns
close_vcd
quit
""" % (bound, transforms - 1, drain))
    xsim(sim, "FFT_TOP", "events.tcl", "events.log")
    vcd = os.path.join(sim, "events.vcd")
    in_beats, out_beats, in_data, out_data = handshakes.read_vcd(vcd)
    os.remove(vcd)

    def samples(data):                 # sample u of a beat: bits [64u+31:64u] real, above it imaginary
        out = []
        for word in data:
            value = int(word.replace("x", "1").replace("z", "1"), 2)
            for u in range(w):
                pair = (value >> (64 * u)) & (2 ** 64 - 1)
                out.append(complex(to_float(pair & 0xffffffff), to_float(pair >> 32)))
        return [out[i:i + n] for i in range(0, len(out) // n * n, n)]
    x, y = samples(in_data), samples(out_data)
    checked = min(len(x), len(y))
    if checked < transforms - 1:
        raise FlowError("only %d transforms completed, see %s/events.log" % (checked, sim))
    error, scale = fft_error(x[:checked], y[:checked])
    res = handshakes.timing(in_beats, out_beats, beats, transforms)
    res.update(hls_report(solution))
    res.update(max_error=error, validation="pass" if error <= 1e-4 * scale else "fail",
               rtl=os.path.join("hls", "build", "FFT_300MHz", "syn", "verilog"), top="FFT_TOP")
    return res


# --------------------------------------------------------------------- Spiral

def spiral_rtl(p, d, transforms=8):
    base = os.path.join(BASELINES, "spiral")
    n, w = p["n"], p["w"]
    core = os.path.join(base, "upstream", "spiral_n%d_w%d%s.v" % (
        n, w, "" if p["radix"] == 2 else "_r%d" % p["radix"]))
    if not os.path.exists(core):
        run(["sh", os.path.join(base, "fetch.sh"), str(n), str(w), str(p["radix"])], d, "fetch.log")
    rtl = fresh(os.path.join(d, "rtl"))
    sim = fresh(os.path.join(d, "sim"))
    shutil.copy(core, rtl)
    run([sys.executable, os.path.join(base, "make_tb.py"), str(n), str(w), str(transforms), sim],
        sim, "make_tb.log")
    run(["xvlog", core, "tb_spiral.v"], sim, "xvlog.log")
    run(["xelab", "tb_spiral", "-s", "spiral_sim", "-timescale", "1ns/1ps"], sim, "xelab.log")
    run(["xsim", "spiral_sim", "-R"], sim, "sim.log")

    def samples(name):
        with open(os.path.join(sim, name)) as f:
            v = [to_float(int(line, 16)) for line in f if line.strip()]
        c = [complex(a, b) for a, b in zip(v[0::2], v[1::2])]
        return [c[i:i + n] for i in range(0, len(c), n)]
    x, y = samples("stim.hex"), samples("out.hex")
    if len(y) != transforms:
        raise FlowError("%d of %d transforms completed, see %s/sim.log" % (len(y), transforms, sim))
    error, scale = fft_error(x, y)
    with open(os.path.join(sim, "sim.log")) as f:
        stat = [tuple(map(int, m)) for m in
                re.findall(r"STAT \d+ first_in (\d+) first_out (\d+) last_out (\d+)", f.read())]
    res = handshakes.completion_stats(stat[0][0], stat[0][1], [s[2] for s in stat])
    res.update(max_error=error, validation="pass" if error <= 1e-3 * scale else "fail",
               rtl="rtl", top="dft_top", clock_port="clk")
    return res


# ------------------------------------------------------------------ StreamNTT

def streamntt_rtl(p, d, transforms=16):
    """One ntt_core of StreamNTT, built by TAPA from the authors' sources."""
    base = os.path.join(BASELINES, "streamntt")
    upstream = os.path.join(base, "upstream")
    n, q, bu = p["n"], p["q"], p["w"] // 2
    d = fresh(os.path.join(d, "tapa"))
    # the authors' generator reads ./templates and writes ./N<N>_BU<BU>_CH1_q<q>
    shutil.copytree(os.path.join(upstream, "templates"), os.path.join(d, "templates"))
    run([sys.executable, os.path.join(upstream, "generate_code.py"), "-N", str(n), "-q", str(q),
         "-BU", str(bu), "-CH", "1", "-RATE", "1.0"], d, "generate.log")
    src = os.path.join(d, "N%d_BU%d_CH1_q%d" % (n, bu, q), "src")
    run(["tapa", "--work-dir", "work", "analyze", "--no-vitis-mode", "-f",
         os.path.join(base, "ntt_kernel_top.cpp"), "-t", "ntt_kernel", "-c", "-I" + src],
        d, "analyze.log")
    hdl = os.path.join(d, "work", "hdl")
    run(["tapa", "--work-dir", "work", "synth", "--part-num", PART, "--clock-period", str(CLOCK),
         "-j", "4", "--keep-hls-work-dir"], d, "synth.log",
        ok=lambda: os.path.exists(os.path.join(hdl, "ntt_core.v")))
    # the files that ntt_core needs, without TAPA's stub of the wrapper
    rtl = fresh(os.path.join(d, "rtl"))
    run([sys.executable, os.path.join(base, "closure.py"), hdl, rtl], d, "closure.log")
    header = os.path.join(src, "ntt.h")
    tb = os.path.join(base, "rtl_tb.py")
    stats = None
    for stall in (0, 1):               # 1: random stalls on every port, a check of the function only
        sim = fresh(os.path.join(d, "sim_stall%d" % stall))
        run([sys.executable, tb, "gen", header, ".", str(transforms), str(stall)], sim, "gen.log")
        for path in glob.glob(os.path.join(rtl, "*.dat")):
            shutil.copy(path, sim)
        run(["xvlog"] + sorted(glob.glob(os.path.join(rtl, "*.v"))), sim, "xvlog.log")
        run(["xvlog", "-sv", "tb.sv"], sim, "xvlog_tb.log")
        run(["xelab", "-debug", "off", "-timescale", "1ns/1ps", "-s", "sim", "work.tb"], sim,
            "xelab.log")
        run(["xsim", "sim", "-runall"], sim, "xsim.log")
        run([sys.executable, tb, "check", header, "."], sim, "check.log")
        if stall == 0:
            with open(os.path.join(sim, "xsim.log")) as f:
                stats = [tuple(map(int, m)) for m in re.findall(
                    r"STAT poly \d+ first_in (\d+) last_in \d+ first_out (\d+) last_out (\d+)",
                    f.read())]
    res = handshakes.completion_stats(stats[0][0], stats[0][1], [s[2] for s in stats])
    res.update(validation="pass", rtl=os.path.join("tapa", "rtl"), top="ntt_core")
    return res


RTL_FLOWS = {"swizzle": swizzle_rtl, "flexllm": flexllm_rtl, "hpfft": hpfft_rtl,
             "spiral": spiral_rtl, "streamntt": streamntt_rtl}


# ------------------------------------------------------------- place and route

IMPL_TCL = """set t0 [clock seconds]
create_project -force pnr ./proj -part %(part)s
set_property target_language Verilog [current_project]
add_files [lsort [glob %(rtl)s/*.v]]
add_files -fileset constrs_1 ./clock.xdc
# floating-point operators that Vitis HLS instantiates
foreach ip [lsort [glob -nocomplain %(rtl)s/*_ip.tcl]] { source $ip }
set_property top %(top)s [current_fileset]
update_compile_order -fileset sources_1
synth_design -top %(top)s -part %(part)s -mode out_of_context
opt_design
place_design
phys_opt_design
route_design
report_utilization -file util.rpt
report_timing_summary -file timing.rpt
report_route_status -file route_status.rpt
set wns [get_property SLACK [get_timing_paths -delay_type max -max_paths 1]]
set f [open result.txt w]
puts $f "wns $wns"
puts $f "version [version -short]"
close $f
"""


def used(report, label):
    m = re.search(r"\|\s*%s\s*\|\s*([\d.]+)\s*\|" % re.escape(label), report)
    if not m:
        raise FlowError("no %s in the utilization report" % label)
    return int(float(m.group(1)))


def pnr(p, d, rtl):
    """Out-of-context synthesis, placement, and routing at 3.333 ns."""
    v = fresh(os.path.join(d, "pnr"))
    source = os.path.join(d, rtl["rtl"])
    for path in glob.glob(os.path.join(source, "*.dat")):       # ROM contents, read from the cwd
        shutil.copy(path, v)
    write(os.path.join(v, "clock.xdc"), "create_clock -period %s -name ap_clk [get_ports %s]\n" % (
        CLOCK, rtl.get("clock_port", "ap_clk")))
    write(os.path.join(v, "impl.tcl"), IMPL_TCL % {"part": PART, "rtl": source, "top": rtl["top"]})
    run(["vivado", "-mode", "batch", "-source", "impl.tcl", "-nojournal", "-log", "vivado.log"], v,
        "stdout.log", ok=lambda: os.path.exists(os.path.join(v, "result.txt")))
    with open(os.path.join(v, "result.txt")) as f:
        result = dict(line.split() for line in f if line.strip())
    with open(os.path.join(v, "util.rpt")) as f:
        util = f.read()
    with open(os.path.join(v, "route_status.rpt")) as f:
        m = re.search(r"# of nets with routing errors\.*\s*:\s*(\d+)", f.read())
    wns = float(result["wns"])
    res = {"lut": used(util, "CLB LUTs"), "ff": used(util, "CLB Registers"), "dsp": used(util, "DSPs"),
           "bram18": 2 * used(util, "RAMB36/FIFO*") + used(util, "RAMB18"),
           "wns_ns": round(wns, 3), "fmax_mhz": round(1000.0 / (CLOCK - wns), 1),
           "route_errors": int(m.group(1)) if m else 0, "vivado_version": result["version"]}
    shutil.rmtree(os.path.join(v, "proj"), ignore_errors=True)  # intermediate files of Vivado
    return res


def step(name, point, d, function, *args):
    """Runs one step unless its result exists. Returns the result."""
    path = os.path.join(d, name + ".json")
    if os.path.exists(path):
        with open(path) as f:
            return json.load(f)
    start = time.time()
    res = function(point, d, *args)
    res["seconds"] = int(time.time() - start)
    with open(path + ".tmp", "w") as f:
        json.dump(res, f, indent=1, sort_keys=True)
        f.write("\n")
    os.rename(path + ".tmp", path)
    return res


def rtl_step(point, d):
    return step("rtl", point, d, RTL_FLOWS[point["flow"]])


def pnr_step(point, d, rtl):
    return step("pnr", point, d, pnr, rtl)
