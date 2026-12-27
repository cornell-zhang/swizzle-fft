#!/bin/sh
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
# Fetches HP-FFT (https://github.com/UCLA-VAST/HP-FFT-HLS) at the commit of the
# paper into upstream/. The repository carries no license file, so its sources
# are fetched, not redistributed here.
set -eu
COMMIT=c4611b8402d82b3d2ea2603eb4070b7ec5d269fe
cd "$(dirname "$0")"
if [ ! -d upstream/.git ]; then
  git clone -q https://github.com/UCLA-VAST/HP-FFT-HLS.git upstream
fi
git -C upstream checkout -q "$COMMIT"
echo "upstream/: HP-FFT $COMMIT"
