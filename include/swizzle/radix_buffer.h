// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Banked buffer with an XOR-swizzled layout for constant-geometry radix-2^K
// stages.
//
// The buffer holds a stream that arrives in natural order, W values per beat,
// and returns the P = 2^K operands (u, u + N/P, ..., u + (P-1)N/P) of W/P
// butterflies per cycle, in increasing base order u. Its layout is
//     bank(x) = (x mod W) ^ (top K bits of x) << (log2(W) - K),
//     row(x)  = (x >> log2(W)) mod 2R,          R = N/W beats per transform,
// so the operand number permutes the top K bank bits. Every bank serves one
// write and one read per cycle, so the caller keeps writing new beats while it
// reads. The runtime part of the layout is one K-bit XOR permutation of the
// lanes per direction (K layers of swaps) and the row addresses.
//
// With K = 1 the layout is that of StageBuffer<T, LOG2W, LOG2N - 1>.
//
// Usage (see pipeline_banked.h):
//     RadixBuffer<T, LOG2W, LOG2N, K> buf;
//     buf.read(c, op);       // read beat c = t - buf.LAG, once t >= buf.LAG
//     buf.write(t, beat);    // write beat t
#ifndef SWIZZLE_RADIX_BUFFER_H_
#define SWIZZLE_RADIX_BUFFER_H_

#include "layout.h"

namespace swizzle {

template <typename T, int LOG2W, int LOG2N, int K>
struct RadixBuffer {
  static_assert(LOG2W >= 1 && LOG2W <= f2::kMaxBankBits, "unsupported number of lanes");
  static_assert(K >= 1 && K <= LOG2W, "a radix-2^K butterfly needs W >= 2^K lanes");
  static_assert(LOG2N - K >= LOG2W, "a radix-2^K stage needs N/2^K >= W");
  static_assert(f2::serves(f2::radix_map(LOG2W, LOG2N, K), f2::write_pattern(LOG2W)),
                "layout conflicts on natural-order writes");
  static_assert(f2::serves(f2::radix_map(LOG2W, LOG2N, K), f2::radix_pattern(LOG2W, LOG2N, K)),
                "layout conflicts on the butterfly reads");

  enum : unsigned {
    W = 1u << LOG2W,
    P = 1u << K,                         // operands per butterfly
    M = W / P,                           // butterflies per beat
    LOG2R = LOG2N - LOG2W,
    R = 1u << LOG2R,                     // beats per transform
    ROWS = 2 * R,                        // two transforms
    SHIFT = LOG2W - K,                   // position of the swizzled bank bits
    LAG = (P - 1) * (R / P) + 1          // beats from a write to the first read
  };

  T mem[W][ROWS];
  RadixBuffer() {
#pragma HLS array_partition variable=mem dim=1 type=complete
  }

  // Stores beat t of the natural-order stream (elements t*W .. t*W + W-1).
  void write(unsigned t, const T v[W]) {
#pragma HLS inline
    const unsigned q = ((t & (R - 1)) >> (LOG2R - K)) & (P - 1);   // top K index bits
    const unsigned row = t & (ROWS - 1);
    for (unsigned b = 0; b < W; b++) {
#pragma HLS unroll
      mem[b][row] = v[b ^ (q << SHIFT)];
    }
  }

  // Returns the operands of butterflies u = c*M .. c*M + M-1 of the current
  // transform: op[i][m] is element u + i*N/P of butterfly u = c*M + m.
  void read(unsigned c, T op[P][M]) {
#pragma HLS inline
    const unsigned cc = c & (R - 1);
    const unsigned q = cc & (P - 1);                                // bank bits of the bases
    const unsigned base = (((c >> LOG2R) & 1u) << LOG2R) | (cc >> K);
    T a[W];
    for (unsigned b = 0; b < W; b++) {
#pragma HLS unroll
      const unsigned i = (b >> SHIFT) ^ q;                          // operand held by bank b
      a[b] = mem[b][base + i * (R / P)];
    }
    for (unsigned i = 0; i < P; i++) {
#pragma HLS unroll
      for (unsigned m = 0; m < M; m++) {
#pragma HLS unroll
        op[i][m] = a[((i ^ q) << SHIFT) | m];
      }
    }
  }
};

}  // namespace swizzle

#endif
