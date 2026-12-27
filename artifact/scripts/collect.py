#!/usr/bin/env python3
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Collects the results of one or more work directories in one CSV file.

usage: collect.py <out.csv> [<work directory>...]     (default artifact/work)

The file works as --data of every report. Later directories take precedence.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from results import WORK, read_work, write_csv  # noqa: E402

if len(sys.argv) < 2:
    sys.exit(__doc__)
rows = {}
for work in sys.argv[2:] or [WORK]:
    rows.update(read_work(work))
write_csv(sys.argv[1], rows)
print("%d points" % len(rows))
