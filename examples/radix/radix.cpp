// Copyright SwizzleFFT authors.
// SPDX-License-Identifier: MIT

// The radix as a template argument: one 1,024-point FFT, built from the
// streaming and from the banked pipeline, for any plan of radices.
//   swizzle::Radix<4>              radix 4 in every stage
//   swizzle::Stages<8, 8, 4, 4>    one radix per stage, first stage first
#include "swizzle/butterfly.h"
#include "swizzle/pipeline_banked.h"
#include "swizzle/reorder.h"
#include "swizzle/stream_radix.h"

enum { LOG2N = 10, LOG2W = 4, BATCH = 4, N = 1 << LOG2N, W = 1 << LOG2W, BEATS = BATCH * N / W };

using Beat = swizzle::Beat<swizzle::cfloat, W>;

// The output order of the streaming pipeline depends on the plan, so the
// reorder takes the same plan.
template <typename PLAN>
void streaming_fft(hls::stream<Beat>& in, hls::stream<Beat>& out) {
#pragma HLS dataflow
  hls::stream<Beat> unordered;
#pragma HLS stream variable=unordered depth=8
  swizzle::stream_radix_pipeline<swizzle::Fft, LOG2N, LOG2W, BATCH, PLAN>(in, unordered);
  swizzle::bitrev_reorder<swizzle::cfloat, LOG2N, LOG2W,
                          swizzle::StreamRadixOrder<LOG2N, LOG2W, PLAN>, BEATS>(unordered, out);
}

// The banked pipeline has the same output order for every plan.
template <typename PLAN>
void banked_fft(hls::stream<Beat>& in, hls::stream<Beat>& out) {
#pragma HLS dataflow
  hls::stream<Beat> reversed;
#pragma HLS stream variable=reversed depth=8
  swizzle::banked_pipeline<swizzle::Fft, LOG2N, LOG2W, BATCH, PLAN>(in, reversed);
  swizzle::bitrev_reorder<swizzle::cfloat, LOG2N, LOG2W, swizzle::IdentityOrder, BEATS>(
      reversed, out);
}

// A top-level function for synthesis picks one plan.
void fft1024_mixed(hls::stream<Beat>& in, hls::stream<Beat>& out) {
  streaming_fft<swizzle::Stages<8, 8, 4, 4> >(in, out);
}

#ifndef __SYNTHESIS__
#include <cmath>
#include <cstdio>

typedef void (*Kernel)(hls::stream<Beat>&, hls::stream<Beat>&);

// Transform k holds a complex tone in bin 7k + 1, which the FFT turns into a
// single peak of height N.
static int check(const char* name, Kernel fft) {
  hls::stream<Beat> in, out;
  const double pi = std::acos(-1.0);
  for (int k = 0; k < BATCH; k++) {
    for (int t = 0; t < N / W; t++) {
      Beat x;
      for (int l = 0; l < W; l++) {
        const double phase = 2 * pi * (7 * k + 1) * (t * W + l) / N;
        x.lane[l].re = float(std::cos(phase));
        x.lane[l].im = float(std::sin(phase));
      }
      in.write(x);
    }
  }
  fft(in, out);
  double worst = 0;
  for (int k = 0; k < BATCH; k++) {
    for (int t = 0; t < N / W; t++) {
      const Beat y = out.read();
      for (int l = 0; l < W; l++) {
        const double expected = t * W + l == 7 * k + 1 ? N : 0;
        worst = std::fmax(worst, std::hypot(y.lane[l].re - expected, y.lane[l].im));
      }
    }
  }
  const bool pass = worst < 1e-2 && out.empty();
  std::printf("radix: %-30s largest error %.1e of peak %d, %s\n", name, worst, N,
              pass ? "PASS" : "FAIL");
  return pass ? 0 : 1;
}

int main() {
  int failed = 0;
  failed += check("streaming, radix 2", streaming_fft<swizzle::Radix<2> >);
  failed += check("streaming, radix 4", streaming_fft<swizzle::Radix<4> >);
  failed += check("streaming, radix 8", streaming_fft<swizzle::Radix<8> >);
  failed += check("streaming, radices 8, 8, 4, 4", fft1024_mixed);
  failed += check("banked, radix 2", banked_fft<swizzle::Radix<2> >);
  failed += check("banked, radix 4", banked_fft<swizzle::Radix<4> >);
  failed += check("banked, radix 8", banked_fft<swizzle::Radix<8> >);
  failed += check("banked, radices 8, 8, 4, 4", banked_fft<swizzle::Stages<8, 8, 4, 4> >);
  return failed;
}
#endif
