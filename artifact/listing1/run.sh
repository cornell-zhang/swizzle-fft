#!/bin/sh
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
set -e
cd "$(dirname "$0")"
mkdir -p out
${CXX:-c++} -std=c++14 -O1 -Wall -Wextra -Wno-unknown-pragmas -I../../tests/sim -I../../include \
    ../../examples/stage_buffer/stage_buffer.cpp -o out/stage_buffer
out/stage_buffer | tee out/report.txt
