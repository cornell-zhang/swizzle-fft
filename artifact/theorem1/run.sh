#!/bin/sh
# Copyright SwizzleFFT authors.
# SPDX-License-Identifier: MIT
cd "$(dirname "$0")" || exit 1
exec ${PYTHON:-python3} check_theorem.py
