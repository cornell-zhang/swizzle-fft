// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Common types of the swizzle HLS library.
#ifndef SWIZZLE_COMMON_H_
#define SWIZZLE_COMMON_H_

#include <hls_stream.h>

// Every loop of the library is one pipeline at II=1. The default style is a
// flushing pipeline: with Vitis HLS's stalled pipelines (stp), the last beats
// of a call stay inside a stage until the next call delivers data.
// Override with -DSWIZZLE_PIPELINE_STYLE=stp|flp|frp.
#ifndef SWIZZLE_PIPELINE_STYLE
#define SWIZZLE_PIPELINE_STYLE flp
#endif
#define SWIZZLE_PRAGMA_STR(x) _Pragma(#x)
#define SWIZZLE_PRAGMA(x) SWIZZLE_PRAGMA_STR(x)
#define SWIZZLE_PIPELINE SWIZZLE_PRAGMA(HLS pipeline II = 1 style = SWIZZLE_PIPELINE_STYLE)

namespace swizzle {

// One stream beat: the W values that move in the same cycle.
template <typename T, int W>
struct Beat {
  T lane[W];
};

// Single-precision complex sample. A plain struct, so arrays of it need no
// constructor loops in hardware.
struct cfloat {
  float re;
  float im;
};

constexpr unsigned bit_reverse(unsigned x, int bits) {
  unsigned r = 0;
  for (int i = 0; i < bits; i++) r = (r << 1) | ((x >> i) & 1u);
  return r;
}

// Rotate the low `bits` bits of x left by one.
constexpr unsigned rotl1(unsigned x, int bits) {
  return bits <= 1 ? x : (((x << 1) | (x >> (bits - 1))) & ((1u << bits) - 1u));
}

// The same two functions for run-time values inside pipelined loops. They are
// inlined, so they become wiring: a flushing pipeline cannot contain calls.
template <int BITS>
inline unsigned reverse_bits(unsigned x) {
#pragma HLS inline
  unsigned r = 0;
  for (int i = 0; i < BITS; i++) {
#pragma HLS unroll
    r |= ((x >> i) & 1u) << (BITS - 1 - i);
  }
  return r;
}

template <int BITS>
inline unsigned rotate_left1(unsigned x) {
#pragma HLS inline
  return BITS <= 1 ? x : (((x << 1) | (x >> (BITS > 1 ? BITS - 1 : 0))) & ((1u << BITS) - 1u));
}

}  // namespace swizzle

#endif
