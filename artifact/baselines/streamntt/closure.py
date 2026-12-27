#!/usr/bin/env python3
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Copies the .v and .dat files that module ntt_core needs.

usage: closure.py <work/hdl of TAPA> <out dir>

TAPA writes more modules than one ntt_core uses, among them the stub of the
wrapper task (ntt_kernel), so the comparison takes the files reachable from
ntt_core only.
"""
import glob
import os
import re
import shutil
import sys

hdl, out = sys.argv[1], sys.argv[2]
sources = {}
for path in glob.glob(os.path.join(hdl, "*.v")):
    with open(path) as f:
        sources[os.path.basename(path)] = f.read()
defined_in = {}
for name, text in sources.items():
    for module in re.findall(r"^\s*module\s+(\w+)", text, re.M):
        defined_in[module] = name

seen, stack = set(), ["ntt_core"]
while stack:
    module = stack.pop()
    if module in seen:
        continue
    seen.add(module)
    words = set(re.findall(r"\w+", re.sub(r"//.*", "", sources[defined_in[module]])))
    stack += [m for m in defined_in if m in words and m not in seen]

files = set(defined_in[m] for m in seen)
for name in list(files):
    files.update(re.findall(r'\$readmemh\("\./([^"]+)"', sources[name]))
for name in sorted(files):
    shutil.copy(os.path.join(hdl, name), out)
print("%d files for ntt_core" % len(files))
