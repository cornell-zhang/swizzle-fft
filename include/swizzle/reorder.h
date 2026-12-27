// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Output reordering in double buffers.
//
// beat_reorder permutes whole beats: every lane uses the same row address, so
// lanes never cross. bitrev_reorder turns a natural-order stream of an n-bit
// index space into bit-reversed order, which crosses lanes. Its buffer uses the
// layout bank bit i = x_i ^ x_{i+d}, d = max(w, n-w), which serves natural-order
// writes and bit-reversed reads with one write and one read per bank per cycle.
//
// ORDER::at<BITS>(tau) gives, for the beat that arrives at position tau of a
// transform of 2^BITS beats, the beat position it must take in the reordered or
// natural-order stream. Both processes consume and produce BEATS beats per call and add a
// latency of one transform (R beats).
#ifndef SWIZZLE_REORDER_H_
#define SWIZZLE_REORDER_H_

#include "common.h"
#include "layout.h"

namespace swizzle {

// Beats already arrive in order.
struct IdentityOrder {
  template <int BITS>
  static unsigned at(unsigned tau) {
#pragma HLS inline
    return tau;
  }
};

// Output of stream_pipeline: beat tau holds the elements whose index, without
// its lane bits, is tau rotated left by one.
struct StreamOrder {
  template <int BITS>
  static unsigned at(unsigned tau) {
#pragma HLS inline
    return rotate_left1<BITS>(tau);
  }
};

// Output of stream_pipeline for a transform with bit-reversed results (FFT):
// position of beat tau inside the block of bins that each lane holds.
struct StreamBitrevOrder {
  template <int BITS>
  static unsigned at(unsigned tau) {
#pragma HLS inline
    return reverse_bits<BITS>(rotate_left1<BITS>(tau));
  }
};

template <typename T, int LOG2N, int LOG2W, typename ORDER, unsigned BEATS>
void beat_reorder(hls::stream<Beat<T, 1 << LOG2W> >& in,
                  hls::stream<Beat<T, 1 << LOG2W> >& out) {
  enum : unsigned { W = 1u << LOG2W, LOG2R = LOG2N - LOG2W, R = 1u << LOG2R };
  static_assert(BEATS % R == 0, "BEATS must be a whole number of transforms");

  T mem[W][2 * R];
#pragma HLS array_partition variable=mem dim=1 type=complete

  for (unsigned t = 0; t < BEATS + R; t++) {
    SWIZZLE_PIPELINE
    Beat<T, W> y;
    if (t >= R) {
      const unsigned c = t - R;
      const unsigned row = (((c >> LOG2R) & 1u) << LOG2R) | (c & (R - 1));
      for (unsigned lane = 0; lane < W; lane++) {
#pragma HLS unroll
        y.lane[lane] = mem[lane][row];
      }
    }
    if (t < BEATS) {
      const Beat<T, W> x = in.read();
      const unsigned row =
          (((t >> LOG2R) & 1u) << LOG2R) | ORDER::template at<LOG2R>(t & (R - 1));
      for (unsigned lane = 0; lane < W; lane++) {
#pragma HLS unroll
        mem[lane][row] = x.lane[lane];
      }
    }
    if (t >= R) out.write(y);
  }
}

// Input: beat with ORDER::at(tau) = c holds elements c*W .. c*W + W-1 of an
// array stored in natural order. Output: beat c holds the elements at the
// bit-reversed positions of c*W .. c*W + W-1, i.e. the array in bit-reversed
// order, W consecutive values per beat.
template <typename T, int LOG2N, int LOG2W, typename ORDER, unsigned BEATS>
void bitrev_reorder(hls::stream<Beat<T, 1 << LOG2W> >& in,
                    hls::stream<Beat<T, 1 << LOG2W> >& out) {
  enum : unsigned { W = 1u << LOG2W, LOG2R = LOG2N - LOG2W, R = 1u << LOG2R };
  // K = min(w, n-w) bank bits are swizzled, with the top K bits of the row
  // index. For N < W*W the remaining bank bits are index bits n-w .. w-1, which
  // the bit-reversed read also varies: the swap layer then acts on a rotation.
  enum : unsigned {
    K = LOG2W < LOG2N - LOG2W ? LOG2W : LOG2N - LOG2W,
    KMASK = (1u << K) - 1,
    ROW_SHIFT = LOG2R - K,
    ROT = LOG2W - K
  };
  static_assert(BEATS % R == 0, "BEATS must be a whole number of transforms");
  static_assert(f2::serves(f2::bitrev_map(LOG2N, LOG2W), f2::write_pattern(LOG2W)),
                "layout conflicts on natural-order writes");
  static_assert(f2::serves(f2::bitrev_map(LOG2N, LOG2W), f2::bitrev_pattern(LOG2N, LOG2W)),
                "layout conflicts on bit-reversed reads");

  T mem[W][2 * R];
#pragma HLS array_partition variable=mem dim=1 type=complete

  for (unsigned t = 0; t < BEATS + R; t++) {
    SWIZZLE_PIPELINE
    Beat<T, W> y;
    if (t >= R) {
      const unsigned c = t - R;
      const unsigned block = ((c >> LOG2R) & 1u) << LOG2R;
      const unsigned rc = reverse_bits<LOG2R>(c & (R - 1));
      const unsigned q = rc & KMASK;                // swizzle bits of this cycle
      T d[W];
      for (unsigned b = 0; b < W; b++) {
#pragma HLS unroll
        d[b] = mem[b][block | (((b & KMASK) ^ q) << ROW_SHIFT) | (rc >> K)];
      }
      for (unsigned lane = 0; lane < W; lane++) {
#pragma HLS unroll
        const unsigned h = reverse_bits<LOG2W>(lane);
        const unsigned rotated = ((h >> ROT) | (h << (LOG2W - ROT))) & (W - 1);
        y.lane[lane] = d[rotated ^ q];
      }
    }
    if (t < BEATS) {
      const Beat<T, W> x = in.read();
      const unsigned block = ((t >> LOG2R) & 1u) << LOG2R;
      const unsigned c = ORDER::template at<LOG2R>(t & (R - 1));
      const unsigned q = (c >> ROW_SHIFT) & KMASK;
      for (unsigned b = 0; b < W; b++) {
#pragma HLS unroll
        mem[b][block | c] = x.lane[b ^ q];
      }
    }
    if (t >= R) out.write(y);
  }
}

}  // namespace swizzle

#endif
