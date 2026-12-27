#!/bin/sh
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
# Fetches StreamNTT (https://github.com/applesforme/StreamNTT) at the commit of
# the paper into upstream/. The repository carries no license file, so its
# sources are fetched, not redistributed here.
set -eu
COMMIT=a154bd475655559b336e7456e96628d9b0a95245
cd "$(dirname "$0")"
if [ ! -d upstream/.git ]; then
  git clone -q https://github.com/applesforme/StreamNTT.git upstream
fi
git -C upstream checkout -q "$COMMIT"
echo "upstream/: StreamNTT $COMMIT"
