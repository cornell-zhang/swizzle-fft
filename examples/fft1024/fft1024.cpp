// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// A complete 1,024-point complex FP32 FFT on 16 samples per cycle, in natural
// order at both ends, built from the pipeline and reorder templates.
#include "swizzle/butterfly.h"
#include "swizzle/pipeline_banked.h"
#include "swizzle/reorder.h"

enum { LOG2N = 10, LOG2W = 4, BATCH = 32, N = 1 << LOG2N, W = 1 << LOG2W };

using Beat = swizzle::Beat<swizzle::cfloat, W>;

// One call transforms BATCH blocks of N samples back to back.
void fft1024(hls::stream<Beat>& in, hls::stream<Beat>& out) {
#pragma HLS dataflow
  hls::stream<Beat> reversed;
#pragma HLS stream variable=reversed depth=8
  swizzle::banked_pipeline<swizzle::Fft, LOG2N, LOG2W, BATCH>(in, reversed);
  swizzle::bitrev_reorder<swizzle::cfloat, LOG2N, LOG2W, swizzle::IdentityOrder, BATCH * N / W>(
      reversed, out);
}

#ifndef __SYNTHESIS__
#include <cmath>
#include <cstdio>

// Transform k holds a complex tone in bin 7k, which the FFT turns into a single
// peak of height N.
int main() {
  hls::stream<Beat> in, out;
  const double pi = std::acos(-1.0);
  for (int k = 0; k < BATCH; k++) {
    for (int t = 0; t < N / W; t++) {
      Beat x;
      for (int l = 0; l < W; l++) {
        const double phase = 2 * pi * 7 * k * (t * W + l) / N;
        x.lane[l].re = float(std::cos(phase));
        x.lane[l].im = float(std::sin(phase));
      }
      in.write(x);
    }
  }
  fft1024(in, out);
  double worst = 0;
  for (int k = 0; k < BATCH; k++) {
    for (int t = 0; t < N / W; t++) {
      const Beat y = out.read();
      for (int l = 0; l < W; l++) {
        const double expected = t * W + l == 7 * k ? N : 0;
        worst = std::fmax(worst, std::hypot(y.lane[l].re - expected, y.lane[l].im));
      }
    }
  }
  std::printf("fft1024: %d tones, largest error %.1e of peak %d, %s\n", BATCH, worst, N,
              worst < 1e-2 ? "PASS" : "FAIL");
  return worst < 1e-2 ? 0 : 1;
}
#endif
