#!/bin/sh
# Copyright SwizzleFFT authors.
# SPDX-License-Identifier: MIT
#
# usage: run.sh [-j JOBS] [--steps rtl,pnr]
# Runs all design points of this item with Vitis (finished steps are skipped),
# then writes the report to out/.
cd "$(dirname "$0")" || exit 1
${PYTHON:-python3} ../scripts/run.py "$@" figure3 || echo "Not all points finished. The report covers the finished ones." >&2
exec ${PYTHON:-python3} report.py
