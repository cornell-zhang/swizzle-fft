#!/bin/sh
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
# Fetch FlexLLM's FHT module at a pinned commit into upstream/ (not tracked:
# the FlexLLM repository carries no license file, so its source is not copied
# into this repository).
set -eu
COMMIT=8fb9bab4f0ffabad1970b81ce34e857e70822ff0
SHA256=300ce26fe2adaf9079a96534f286286d0b7cda69da7f1e63115675c8cbdfbc9b
URL=https://raw.githubusercontent.com/Crazy-James26/FlexLLM/$COMMIT/Modules/FHT.h

cd "$(dirname "$0")"
mkdir -p upstream
curl -fsSL -o upstream/FHT.h "$URL"
if command -v sha256sum >/dev/null 2>&1; then
  GOT=$(sha256sum upstream/FHT.h | cut -d' ' -f1)
else
  GOT=$(shasum -a 256 upstream/FHT.h | cut -d' ' -f1)
fi
if [ "$GOT" != "$SHA256" ]; then
  echo "upstream/FHT.h: checksum mismatch ($GOT)" >&2
  exit 1
fi
echo "upstream/FHT.h: FlexLLM $COMMIT, checksum OK"
