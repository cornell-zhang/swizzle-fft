#!/usr/bin/env python3
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Writes the FFT.cpp and FFT.h of one HP-FFT design point of the paper.

usage: make_variant.py <N> <UF> <out dir>

UF is HP-FFT's unrolling factor, W = 2*UF samples per cycle. The released
sources reach the interval of the design with UF = 1 and 2. With Vitis HLS
2023.2 the larger ones do not, so the paper applies the pragma edits below
(Section 5.1). No arithmetic and no loop changes. Every edit asserts that it
found its target, so an edit cannot silently do nothing.

  UF = 4       The bit-reversal stage gets static scratch arrays, which removes
               the initialization loops of std::complex, and is pipelined as a
               function with II = N/(2*UF), so that successive reversals overlap.
  UF = 8       data_2: cyclic factor 2*UF -> 4*UF.
  UF = 16      data_3: cyclic factor 2*UF -> 4*UF.
  UF = 32      data_4: cyclic factor 2*UF -> 4*UF.
               One butterfly stage otherwise runs out of memory ports.
"""
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def reverse_stage(code):
    """Span of the function reverse_input_stream_UF<n>."""
    start = re.search(r"^void reverse_input_stream_UF\d+ ?\(", code, re.M)
    assert start, "bit-reversal stage not found"
    end = re.compile(r"^\}", re.M).search(code, start.end())
    assert end, "end of the bit-reversal stage not found"
    return start.start(), end.end()


def static_arrays(code):
    """Static storage for the scratch arrays declared before the first loop."""
    start, end = reverse_stage(code)
    body = code[start:end]
    loop = re.search(r"^[ \t]*\w+: for ", body, re.M)
    cut = loop.start() if loop else len(body)
    head, count = re.subn(r"^([ \t]*)complex<float>( \w+\[)", r"\1static complex<float>\2",
                          body[:cut], flags=re.M)
    assert count >= 1, "no scratch arrays found"
    return code[:start] + head + body[cut:] + code[end:]


def function_pipeline(code):
    """Pipeline the whole bit-reversal stage instead of its loops."""
    start, end = reverse_stage(code)
    body, count = re.subn(r"^[ \t]*#pragma HLS pipeline([ \t]+II=\d+)?[ \t]*\n", "",
                          code[start:end], flags=re.M)
    assert count >= 1, "no loop pipeline pragmas found"
    brace = body.index("{") + 1
    body = body[:brace] + "\n    #pragma HLS pipeline II=FFT_NUM/(2*UF)\n" + body[brace:]
    return code[:start] + body + code[end:]


def partition(code, name):
    """Cyclic partition factor 4*UF for one inter-stage array."""
    code, count = re.subn(
        r"^([ \t]*)#pragma HLS array_partition variable=%s type=cyclic factor=UF\*2 dim=1[ \t]*$" % name,
        r"\1#pragma HLS array_partition variable=%s type=cyclic factor=UF*4 dim=1" % name,
        code, flags=re.M)
    assert count == 1, "expected one partition pragma for %s, found %d" % (name, count)
    return code


def variant(code, uf):
    if uf == 4:
        return function_pipeline(static_arrays(code))
    if uf in (8, 16, 32):
        return partition(code, {8: "data_2", 16: "data_3", 32: "data_4"}[uf])
    return code


def main():
    n, uf, out = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]
    src = os.path.join(HERE, "upstream", "n%d" % n, "UF%d" % uf)
    with open(os.path.join(src, "FFT.cpp")) as f:
        code = f.read()
    if not os.path.isdir(out):
        os.makedirs(out)
    with open(os.path.join(out, "FFT.cpp"), "w") as f:
        f.write(variant(code, uf))
    shutil.copy(os.path.join(src, "FFT.h"), out)


if __name__ == "__main__":
    main()
