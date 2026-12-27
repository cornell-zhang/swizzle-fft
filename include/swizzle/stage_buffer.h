// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Banked buffer with an XOR-swizzled layout for stride-2^S butterflies.
//
// The buffer holds a stream that arrives in natural order, W values per beat,
// and returns the operand pairs (x, x + 2^S) of W/2 butterflies per cycle in
// increasing base order. Its layout is
//     bank(x) = (x mod W) ^ (x_S << (log2(W) - 1)),   row(x) = (x >> log2(W)) mod ROWS.
// Every bank serves one write and one read per cycle, so the caller can keep
// writing new beats while it reads. Bank indices are compile-time constants in
// both directions. The runtime part of the layout is one swap of the lane
// halves per direction and the row addresses.
//
// Usage (see pipeline_banked.h):
//     StageBuffer<T, LOG2W, S> buf;   // a local of the process; owns and partitions its banks
//     buf.read(c, lo, hi);            // read beat c = t - buf.LAG, once t >= buf.LAG
//     buf.write(t, beat);             // write beat t
#ifndef SWIZZLE_STAGE_BUFFER_H_
#define SWIZZLE_STAGE_BUFFER_H_

#include "layout.h"

namespace swizzle {

template <typename T, int LOG2W, int S>
struct StageBuffer {
  static_assert(LOG2W >= 1 && LOG2W <= f2::kMaxBankBits, "unsupported number of lanes");
  static_assert(S >= LOG2W, "smaller strides pair lanes of one beat and need no buffer");
  static_assert(f2::serves(f2::stage_map(LOG2W, S), f2::write_pattern(LOG2W)),
                "layout conflicts on natural-order writes");
  static_assert(f2::serves(f2::stage_map(LOG2W, S), f2::stage_pattern(LOG2W, S)),
                "layout conflicts on the butterfly reads");

  enum : unsigned {
    W = 1u << LOG2W,
    H = W / 2,
    SPAN = 1u << (S + 1 - LOG2W),        // beats per block of 2^(S+1) elements
    ROWS = 2 * SPAN,                     // two blocks
    LAG = (1u << (S - LOG2W)) + 1        // beats from a write to the first read
  };

  // The banks. The constructor only states the partition: an initialization
  // would become a loop over the memory on every call.
  T mem[W][ROWS];
  StageBuffer() {
#pragma HLS array_partition variable=mem dim=1 type=complete
  }

  // Stores beat t of the natural-order stream (elements t*W .. t*W + W-1).
  void write(unsigned t, const T v[W]) {
#pragma HLS inline
    const bool swap = (t >> (S - LOG2W)) & 1u;       // x_S of this beat
    const unsigned row = t & (ROWS - 1);
    for (unsigned b = 0; b < W; b++) {
#pragma HLS unroll
      mem[b][row] = swap ? v[b ^ H] : v[b];
    }
  }

  // Returns beat t as it was written (the inverse of write).
  void read_row(unsigned t, T v[W]) {
#pragma HLS inline
    const bool swap = (t >> (S - LOG2W)) & 1u;
    const unsigned row = t & (ROWS - 1);
    T a[W];
    for (unsigned b = 0; b < W; b++) {
#pragma HLS unroll
      a[b] = mem[b][row];
    }
    for (unsigned b = 0; b < W; b++) {
#pragma HLS unroll
      v[b] = swap ? a[b ^ H] : a[b];
    }
  }

  // Returns the operands of butterflies c*W/2 .. c*W/2 + W/2-1: lo[m] is the
  // element whose bit S is clear and hi[m] is its partner 2^S above.
  void read(unsigned c, T lo[H], T hi[H]) {
#pragma HLS inline
    const bool swap = c & 1u;                        // x_{w-1} of the bases
    const unsigned block = (c >> (S + 1 - LOG2W)) & 1u;
    const unsigned row_lo = (block << (S + 1 - LOG2W)) | ((c & (SPAN - 1)) >> 1);
    const unsigned row_hi = row_lo + (1u << (S - LOG2W));
    T a[W];
    for (unsigned b = 0; b < W; b++) {
#pragma HLS unroll
      a[b] = mem[b][((b >= H) != swap) ? row_hi : row_lo];
    }
    for (unsigned m = 0; m < H; m++) {
#pragma HLS unroll
      lo[m] = swap ? a[m + H] : a[m];
      hi[m] = swap ? a[m] : a[m + H];
    }
  }
};

}  // namespace swizzle

#endif
