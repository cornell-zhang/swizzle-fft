// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Streaming realization of the XOR swizzle: a delay-switch-delay element.
//
// On every lane pair (m, m + 2^B) with lane bit B of m clear, the element
// delays the upper lane by D beats, passes both lanes through a 2x2 switch that
// crosses while bit log2(D) of the beat index is one, and delays the lower
// output by D beats. It exchanges lane bit B of the stream layout with time bit
// log2(D), so two elements that were D beats apart in one lane leave in one
// beat on lanes m and m + 2^B. B is the top lane bit unless LANE_BIT says
// otherwise. The element has a latency of D beats and stores W*D values.
//
// The process consumes BEATS beats and produces BEATS beats per call, where
// BEATS is a multiple of 2*D. The delay lines hold no state between calls: a
// call drains them with D extra iterations, and the values that the first D
// iterations read from them never reach the output.
#ifndef SWIZZLE_TRANSPOSITION_H_
#define SWIZZLE_TRANSPOSITION_H_

#include "common.h"

namespace swizzle {

template <typename T, int LOG2W, int LOG2D, unsigned BEATS, int LANE_BIT = LOG2W - 1>
void transposition(hls::stream<Beat<T, 1 << LOG2W> >& in,
                   hls::stream<Beat<T, 1 << LOG2W> >& out) {
  static_assert(LOG2W >= 1 && LOG2D >= 0, "invalid transposition");
  static_assert(LANE_BIT >= 0 && LANE_BIT < LOG2W, "invalid lane bit");
  static_assert(BEATS % (2u << LOG2D) == 0, "BEATS must be a multiple of 2*D");
  enum : unsigned { W = 1u << LOG2W, H = W / 2, D = 1u << LOG2D, B = 1u << LANE_BIT };

  T upper_delay[H][D];   // upper lane of pair m before the switch
  T lower_delay[H][D];   // lower lane of pair m after the switch
#pragma HLS array_partition variable=upper_delay dim=1 type=complete
#pragma HLS array_partition variable=lower_delay dim=1 type=complete
#ifndef __SYNTHESIS__
  for (unsigned m = 0; m < H; m++) {      // defined values for C simulation only
    for (unsigned i = 0; i < D; i++) upper_delay[m][i] = lower_delay[m][i] = T();
  }
#endif

  for (unsigned t = 0; t < BEATS + D; t++) {
    SWIZZLE_PIPELINE
    Beat<T, W> x = Beat<T, W>();
    if (t < BEATS) x = in.read();
    const unsigned slot = t & (D - 1);
    const bool cross = (t >> LOG2D) & 1u;
    Beat<T, W> y;
    for (unsigned m = 0; m < H; m++) {
#pragma HLS unroll
      const unsigned lo = ((m >> LANE_BIT) << (LANE_BIT + 1)) | (m & (B - 1));
      const unsigned hi = lo | B;
      const T delayed = upper_delay[m][slot];
      upper_delay[m][slot] = x.lane[hi];
      const T to_lower = cross ? delayed : x.lane[lo];
      const T to_upper = cross ? x.lane[lo] : delayed;
      y.lane[lo] = lower_delay[m][slot];
      lower_delay[m][slot] = to_lower;
      y.lane[hi] = to_upper;
    }
    if (t >= D) out.write(y);
  }
}

}  // namespace swizzle

#endif
