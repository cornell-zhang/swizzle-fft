// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// One 16-point, four-lane sum/difference stage on a StageBuffer. The butterfly
// partners are 2^S elements apart. Changing S changes the bank map, the row
// addresses, and the read lag, all derived by the buffer. Inputs arrive in
// natural order, and output beat c carries butterflies 2c and 2c + 1.
#include "swizzle/common.h"
#include "swizzle/stage_buffer.h"

using Beat4 = swizzle::Beat<float, 4>;

template <int S>
void banked_stage(hls::stream<Beat4>& in, hls::stream<Beat4>& out) {
  using Buf = swizzle::StageBuffer<float, 2, S>;
  Buf buf;
  for (unsigned t = 0; t < 4 + Buf::LAG; ++t) {
#pragma HLS pipeline II=1
    Beat4 y;
    if (t >= Buf::LAG) {                    // read beat c = t - LAG
      float lo[2], hi[2];
      buf.read(t - Buf::LAG, lo, hi);
      for (unsigned m = 0; m < 2; ++m) {
#pragma HLS unroll
        y.lane[2 * m] = lo[m] + hi[m];
        y.lane[2 * m + 1] = lo[m] - hi[m];
      }
    }
    if (t < 4) buf.write(t, in.read().lane);  // write beat t
    if (t >= Buf::LAG) out.write(y);
  }
}

// Tops for Vitis HLS (run_hls.tcl).
void stage_stride4(hls::stream<Beat4>& in, hls::stream<Beat4>& out) { banked_stage<2>(in, out); }
void stage_stride8(hls::stream<Beat4>& in, hls::stream<Beat4>& out) { banked_stage<3>(in, out); }

#ifndef __SYNTHESIS__
#include <cstdio>

template <int S>
bool check() {
  hls::stream<Beat4> in, out;
  for (unsigned t = 0; t < 4; ++t) {
    Beat4 x;
    for (unsigned l = 0; l < 4; ++l) x.lane[l] = 4 * t + l;
    in.write(x);
  }
  if (S == 2) stage_stride4(in, out);
  else stage_stride8(in, out);
  const unsigned stride = 1u << S;
  bool ok = true;
  for (unsigned c = 0; c < 4; ++c) {
    const Beat4 y = out.read();
    for (unsigned m = 0; m < 2; ++m) {
      const unsigned j = 2 * c + m;                               // butterfly number
      const unsigned base = (j / stride) * 2 * stride + j % stride;  // its first element
      ok = ok && y.lane[2 * m] == float(2 * base + stride) && y.lane[2 * m + 1] == -float(stride);
    }
  }
  std::printf("stride %u: 16 outputs, %s\n", stride, ok ? "PASS" : "FAIL");
  return ok;
}

int main() {
  const bool a = check<2>(), b = check<3>();
  return a && b ? 0 : 1;
}
#endif
