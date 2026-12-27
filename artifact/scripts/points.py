# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Every design point of the paper, and the points behind each table and figure.

A point has a name (also its directory under work/), a flow, the transform size
n, the width w (values per cycle), and the parameters of its flow:

  swizzle    a kernel of this repository (scripts/run_hls.tcl)
  hpfft      HP-FFT (baselines/hpfft)
  spiral     a generated Spiral core (baselines/spiral)
  flexllm    FlexLLM's Hadamard kernel (baselines/flexllm)
  streamntt  one StreamNTT core (baselines/streamntt)
"""
from collections import OrderedDict

WIDTHS = (2, 4, 8, 16, 32, 64)
FHT_WIDTHS = (8, 16, 32)
NTT_CONFIGS = ((256, 7681, 32), (256, 8380417, 16), (1024, 12289, 16), (1024, 3221225473, 8))
ABLATIONS = ("nooverlap", "runtimewrite", "cyclic")

POINTS = OrderedDict()


def log2(x):
    return x.bit_length() - 1


def add(name, flow, n, w, **params):
    POINTS[name] = dict(name=name, flow=flow, n=n, w=w, **params)
    return name


# FFT (Table 1, Fig. 3): additions in LUTs, multipliers with 3 DSPs, natural order.
for _n in (256, 1024):
    for _w in WIDTHS:
        add("hpfft-n%d-w%d" % (_n, _w), "hpfft", _n, _w)
        add("spiral-n%d-w%d" % (_n, _w), "spiral", _n, _w, radix=2)
        add("fft-stream-n%d-w%d" % (_n, _w), "swizzle", _n, _w, kernel="fft_stream", natural=1)
        add("fft-banked-n%d-w%d" % (_n, _w), "swizzle", _n, _w, kernel="fft_banked")
# The default pipeline style of this point does not route without conflicts, so
# Fig. 3 uses free-running pipelines for it (figure3/README.md).
add("fft-stream-n256-w64-frp", "swizzle", 256, 64, kernel="fft_stream", natural=1, style="frp")

# FHT (Table 1, Fig. 4): additions in DSPs, as in FlexLLM, and outputs scaled by
# 1/sqrt(N). The -raw points leave out the scaling.
for _w in FHT_WIDTHS:
    add("flexllm-n8192-w%d" % _w, "flexllm", 8192, _w, normalize=1, batch=3)
    add("fht-iter-n8192-w%d" % _w, "swizzle", 8192, _w, kernel="fht_iter", normalize=1,
        addsub="dsp", batch=3)
    add("fht-stream-n8192-w%d" % _w, "swizzle", 8192, _w, kernel="fht_stream", normalize=1,
        addsub="dsp", batch=4)
    add("fht-banked-n8192-w%d" % _w, "swizzle", 8192, _w, kernel="fht_banked", normalize=1,
        addsub="dsp", batch=4)
    add("flexllm-n8192-w%d-raw" % _w, "flexllm", 8192, _w, normalize=0, batch=3)
    add("fht-iter-n8192-w%d-raw" % _w, "swizzle", 8192, _w, kernel="fht_iter", addsub="dsp",
        batch=3)

# NTT (Table 2).
for _n, _q, _w in NTT_CONFIGS:
    add("streamntt-n%d-q%d-w%d" % (_n, _q, _w), "streamntt", _n, _w, q=_q)
    add("ntt-stream-n%d-q%d-w%d" % (_n, _q, _w), "swizzle", _n, _w, kernel="ntt_stream", q=_q)
    add("ntt-banked-n%d-q%d-w%d" % (_n, _q, _w), "swizzle", _n, _w, kernel="ntt_banked", q=_q)

# Radix-4 and radix-8 streaming FFT (Table 3): multipliers with 2 DSPs, as in Spiral.
for _r in (4, 8):
    for _w in (8, 16, 32):
        add("spiral-n1024-w%d-r%d" % (_w, _r), "spiral", 1024, _w, radix=_r)
        add("fft-stream-n1024-w%d-r%d" % (_w, _r), "swizzle", 1024, _w, kernel="fft_stream",
            natural=1, radix=_r, fmul="fulldsp")

# Ablation of the banked radix-2 FFT (Table 4). Its reference designs are
# fft-banked-n1024-w64 and fft-stream-n1024-w64 above.
for _a in ABLATIONS:
    add("fft-banked-n1024-w64-%s" % _a, "swizzle", 1024, 64, kernel="fft_banked", ablation=_a)


def fft_points(n, w):
    stream = "fft-stream-n%d-w%d" % (n, w) + ("-frp" if (n, w) == (256, 64) else "")
    return ["hpfft-n%d-w%d" % (n, w), "spiral-n%d-w%d" % (n, w), stream,
            "fft-banked-n%d-w%d" % (n, w)]


def fht_points(w):
    return ["%s-n8192-w%d" % (d, w) for d in ("flexllm", "fht-iter", "fht-stream", "fht-banked")]


EXPERIMENTS = OrderedDict([
    ("table1", fft_points(1024, 32) + fht_points(32)),
    ("table2", [name % c for c in NTT_CONFIGS for name in
                ("streamntt-n%d-q%d-w%d", "ntt-stream-n%d-q%d-w%d", "ntt-banked-n%d-q%d-w%d")]),
    ("table3", ["%s-n1024-w%d-r%d" % (d, w, r) for r in (4, 8) for w in (8, 16, 32)
                for d in ("spiral", "fft-stream")]),
    ("table4", ["fft-banked-n1024-w64", "fft-stream-n1024-w64"] +
     ["fft-banked-n1024-w64-%s" % a for a in ABLATIONS]),
    ("figure3", [p for n in (256, 1024) for w in WIDTHS for p in fft_points(n, w)]),
    ("figure4", [p for w in FHT_WIDTHS for p in fht_points(w)] +
     ["%s-n8192-w%d-raw" % (d, w) for w in FHT_WIDTHS for d in ("flexllm", "fht-iter")]),
])
