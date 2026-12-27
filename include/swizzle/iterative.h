// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Iterative transform on one XOR-swizzled buffer.
//
// One row of W/2 butterflies serves all log2(N) stages, as in a folded design.
// The buffer is a StageBuffer with stride N/2: W banks that hold two blocks of
// N values. A pass reads the operand pairs of W/2 butterflies per cycle from
// one block and writes their results, in constant-geometry order, to the other
// block. Every bank serves one read and one write per cycle with constant bank
// indices, so a pass takes N/W cycles and no data is copied or shuffled
// between passes.
//
// The stream carries P = W/2 values per beat: two beats fill one buffer row.
// A transform takes 2*(N/W) cycles to load, log2(N) passes of N/W cycles, and
// 2*(N/W) cycles to unload. Lane l of beat t is element t*P + l at both ends.
//
// BF is a butterfly policy whose butterfly does not depend on the stage
// (Hadamard). OUT::apply is applied to every output value.
#ifndef SWIZZLE_ITERATIVE_H_
#define SWIZZLE_ITERATIVE_H_

#include "common.h"
#include "pipeline_banked.h"
#include "stage_buffer.h"

namespace swizzle {

template <typename BF, int LOG2N, int LOG2W, int BATCH, typename OUT>
void iterative_transform(hls::stream<Beat<typename BF::value_type, 1 << (LOG2W - 1)> >& in,
                         hls::stream<Beat<typename BF::value_type, 1 << (LOG2W - 1)> >& out) {
  typedef typename BF::value_type T;
  typedef StageBuffer<T, LOG2W, LOG2N - 1> Buf;
  enum : unsigned { W = Buf::W, P = W / 2, LOG2R = LOG2N - LOG2W, R = 1u << LOG2R };

  Buf buf;                   // block 0: rows 0 .. R-1, block 1: rows R .. 2R-1

  for (int k = 0; k < BATCH; k++) {
    // Load block 0: beats 2r and 2r+1 form row r.
    T first[P];
    for (unsigned t = 0; t < 2 * R; t++) {
      SWIZZLE_PIPELINE
      const Beat<T, P> x = in.read();
      if (t & 1u) {
        T row[W];
        for (unsigned l = 0; l < P; l++) {
#pragma HLS unroll
          row[l] = first[l];
          row[l + P] = x.lane[l];
        }
        buf.write(t >> 1, row);
      } else {
        for (unsigned l = 0; l < P; l++) {
#pragma HLS unroll
          first[l] = x.lane[l];
        }
      }
    }

    // log2(N) passes, each from one block to the other. A pass ends before the
    // next one starts, and within a pass reads and writes use different blocks.
    for (int s = 0; s < LOG2N; s++) {
#pragma HLS loop_flatten off
      const unsigned src = static_cast<unsigned>(s & 1) << LOG2R;
      const unsigned dst = static_cast<unsigned>((s + 1) & 1) << LOG2R;
      for (unsigned c = 0; c < R; c++) {
        SWIZZLE_PIPELINE
#pragma HLS dependence variable=buf.mem type=inter dependent=false
        T lo[P], hi[P], y[W];
        buf.read(src | c, lo, hi);
        detail::BankedSites<BF, LOG2N, LOG2W, 0, P - 1>::run(lo, hi, c, y);
        buf.write(dst | c, y);
      }
    }

    // Unload the block that holds the result: row r gives beats 2r and 2r+1.
    const unsigned res = static_cast<unsigned>(LOG2N & 1) << LOG2R;
    T second[P];
    for (unsigned t = 0; t < 2 * R; t++) {
      SWIZZLE_PIPELINE
      T v[P];
      if (t & 1u) {
        for (unsigned l = 0; l < P; l++) {
#pragma HLS unroll
          v[l] = second[l];
        }
      } else {
        T row[W];
        buf.read_row(res | (t >> 1), row);
        for (unsigned l = 0; l < P; l++) {
#pragma HLS unroll
          v[l] = row[l];
          second[l] = row[l + P];
        }
      }
      Beat<T, P> y;
      for (unsigned l = 0; l < P; l++) {
#pragma HLS unroll
        y.lane[l] = OUT::apply(v[l]);
      }
      out.write(y);
    }
  }
}

}  // namespace swizzle

#endif
