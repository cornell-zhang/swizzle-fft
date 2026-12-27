#!/bin/sh
# Copyright SwizzleFFT authors.
# SPDX-License-Identifier: MIT
set -e
cd "$(dirname "$0")"
mkdir -p out
${CXX:-c++} -std=c++14 -O1 -Wall -Wextra -Wno-unknown-pragmas -I../../tests/sim -I../../include \
    bank_map.cpp -o out/bank_map
out/bank_map | tee out/report.txt
