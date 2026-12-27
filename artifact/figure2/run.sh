#!/bin/sh
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
set -e
cd "$(dirname "$0")"
mkdir -p out
${CXX:-c++} -std=c++14 -O1 -Wall -Wextra -Wno-unknown-pragmas -I../../tests/sim -I../../include \
    transpositions.cpp -o out/transpositions
out/transpositions | tee out/report.txt
