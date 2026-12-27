#!/bin/sh
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
# usage: fetch.sh <N> <W> [<radix>]     one core
#        fetch.sh all                   the 18 cores of the paper
#
# Generates FFT cores with the Spiral DFT/FFT IP generator
# (https://www.spiral.net/hardware/dftgen.html) and downloads their Verilog to
# upstream/spiral_n<N>_w<W>[_r<radix>].v: forward transform, single-precision
# floating point, fully streaming, W complex words per cycle, radix 2 by default
# (the radix must divide W), natural input and output order, BRAM budget 1000
# (the generator's default).
#
# The generated designs are "for internal, non-commercial research use only and
# not for redistribution", so they are fetched, not part of this repository.
# If the generator is down, place existing copies under upstream/ with the names
# above. Cores that are there already are not fetched again.
set -eu
OUT=$(cd "$(dirname "$0")" && pwd)/upstream
B=https://pmilder.ece.stonybrook.edu/dftgen
mkdir -p "$OUT"

fetch() {  # <N> <W> <radix>
  NAME=spiral_n$1_w$2; [ "$3" = 2 ] || NAME=${NAME}_r$3
  if [ -s "$OUT/$NAME.v" ]; then echo "$NAME.v: present"; return 0; fi
  Q="idN=$1&idStreamWidth=$2&idWidth=1&idTWidth=1&idOrder=0&idScale=0&idBRAM=1000&idRadix=$3&idArch=1&idDataType=1&idInverse=0&idIP=1"
  # The generator names its output by the second of the request: requests are
  # spaced out, and the parameters in the downloaded core are checked.
  sleep 2
  TOKEN=$(curl -fsSL --connect-timeout 15 -m 120 "$B/gen.php?$Q" | sed -n 's/.*filename=\([0-9]*\).*/\1/p' | head -1) || TOKEN=""
  if [ -z "$TOKEN" ]; then
    echo "$NAME.v: no answer from the Spiral generator at $B" >&2
    echo "Try again later, or place an existing copy at $OUT/$NAME.v" >&2
    return 1
  fi
  curl -fsSL -m 1800 -o /dev/null "$B/gen2.php?$Q&filename=$TOKEN"      # runs the generator
  curl -fsSL -m 600 -o "$OUT/$NAME.part" "$B/vfiles/spiral-dft$TOKEN.v"
  if ! grep -q "module dft_top" "$OUT/$NAME.part" ||
     ! grep -q "Input/output stream: $2 complex words per cycle" "$OUT/$NAME.part" ||
     ! grep -q "^// Gap: $(( $1 / $2 ))\$" "$OUT/$NAME.part"; then
    echo "$NAME.v: the downloaded core has other parameters, fetch it again" >&2
    return 1
  fi
  mv "$OUT/$NAME.part" "$OUT/$NAME.v"
  echo "$NAME.v: $(grep -m1 '^// Latency:' "$OUT/$NAME.v" | cut -c4-)"
}

# one request at a time, also when several points run in parallel
if command -v flock >/dev/null 2>&1; then exec 9> "$OUT/.lock"; flock 9; fi
if [ "$1" = all ]; then
  for n in 256 1024; do for w in 2 4 8 16 32 64; do fetch $n $w 2; done; done
  for r in 4 8; do for w in 8 16 32; do fetch 1024 $w $r; done; done
else
  fetch "$1" "$2" "${3:-2}"
fi
