// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Stage buffers of the ablation study (Table 4).
//
// Each buffer has the interface of swizzle::StageBuffer<T, LOG2W, S> (LAG,
// write, read) and changes one mechanism of it, so that banked_pipeline_with
// (swizzle/pipeline_banked.h) differs from banked_pipeline only in that
// mechanism. The butterflies, twiddle ROMs, operator binding, ports, and output
// reordering stay the same.
//
//   NoOverlapBuffer    XOR layout and constant bank indices, but a block is read
//                      only after it has been written completely (lag R instead
//                      of R/2 + 1): no overlap of reads and writes.
//   RuntimeWriteBuffer XOR layout, but every write computes its bank with the
//                      layout's formula at run time, so HLS cannot see that the
//                      writes of one cycle go to distinct banks.
//   CyclicPairBuffer   cyclic layout (bank = x mod W) with the schedule of
//                      StageBuffer. Butterfly partners share a bank, so each
//                      bank serves two reads and one write per cycle, and HLS
//                      resolves the conflict on its own.
//
// These buffers exist for the study only. Designs use swizzle::StageBuffer.
#ifndef SWIZZLE_ABLATION_H_
#define SWIZZLE_ABLATION_H_

#include "swizzle/stage_buffer.h"

namespace swizzle {
namespace ablation {

template <typename T, int LOG2W, int S>
struct NoOverlapBuffer : StageBuffer<T, LOG2W, S> {
  enum : unsigned { LAG = 1u << (S + 1 - LOG2W) };   // one whole block of beats
};

// Runtime bank indices on the writes, constant bank indices on the reads.
// (With runtime indices on the reads as well, Vitis HLS 2023.2 generates RTL
// that fails cosimulation although C simulation passes, so the study measures
// the write side alone.)
template <typename T, int LOG2W, int S>
struct RuntimeWriteBuffer {
  static_assert(LOG2W >= 1 && S >= LOG2W, "stride 2^S >= W");
  enum : unsigned {
    W = 1u << LOG2W,
    H = W / 2,
    LOG2SPAN = S + 1 - LOG2W,
    SPAN = 1u << LOG2SPAN,               // beats per block of 2^(S+1) elements
    ROWS = 2 * SPAN,
    LAG = (1u << (S - LOG2W)) + 1
  };

  T mem[W][ROWS];
  RuntimeWriteBuffer() {
#pragma HLS array_partition variable=mem dim=1 type=complete
  }

  // The XOR layout of StageBuffer, evaluated per element.
  static unsigned bank(unsigned x) {
#pragma HLS inline
    return (x & (W - 1)) ^ (((x >> S) & 1u) << (LOG2W - 1));
  }

  void write(unsigned t, const T v[W]) {
#pragma HLS inline
    const unsigned row = t & (ROWS - 1);
    const unsigned base = (t & (SPAN - 1)) << LOG2W;    // element index within the block
    for (unsigned l = 0; l < W; l++) {
#pragma HLS unroll
      mem[bank(base | l)][row] = v[l];
    }
  }

  void read(unsigned c, T lo[H], T hi[H]) {
#pragma HLS inline
    const bool swap = c & 1u;
    const unsigned block = ((c >> LOG2SPAN) & 1u) << LOG2SPAN;
    const unsigned row_lo = block | ((c & (SPAN - 1)) >> 1);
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

template <typename T, int LOG2W, int S>
struct CyclicPairBuffer {
  static_assert(LOG2W >= 1 && S >= LOG2W, "stride 2^S >= W");
  enum : unsigned {
    W = 1u << LOG2W,
    H = W / 2,
    LOG2SPAN = S + 1 - LOG2W,
    SPAN = 1u << LOG2SPAN,
    ROWS = 2 * SPAN,
    LAG = (1u << (S - LOG2W)) + 1
  };

  T mem[W][ROWS];
  CyclicPairBuffer() {
#pragma HLS array_partition variable=mem dim=1 type=complete
  }

  void write(unsigned t, const T v[W]) {
#pragma HLS inline
    const unsigned row = t & (ROWS - 1);
    for (unsigned b = 0; b < W; b++) {
#pragma HLS unroll
      mem[b][row] = v[b];
    }
  }

  // Butterflies c*W/2 + m: both operands lie in bank (c mod 2) * W/2 + m, at
  // rows 2^(S - log2 W) apart. Every bank reads both rows (constant indices).
  void read(unsigned c, T lo[H], T hi[H]) {
#pragma HLS inline
    const bool swap = c & 1u;
    const unsigned block = ((c >> LOG2SPAN) & 1u) << LOG2SPAN;
    const unsigned row_lo = block | ((c & (SPAN - 1)) >> 1);
    const unsigned row_hi = row_lo + (1u << (S - LOG2W));
    T a[W], b2[W];
    for (unsigned b = 0; b < W; b++) {
#pragma HLS unroll
      a[b] = mem[b][row_lo];
      b2[b] = mem[b][row_hi];
    }
    for (unsigned m = 0; m < H; m++) {
#pragma HLS unroll
      lo[m] = swap ? a[m + H] : a[m];
      hi[m] = swap ? b2[m + H] : b2[m];
    }
  }
};

}  // namespace ablation
}  // namespace swizzle

#endif
