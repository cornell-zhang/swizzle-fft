#!/bin/sh
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
cd "$(dirname "$0")" || exit 1
exec ${PYTHON:-python3} check_theorem.py
