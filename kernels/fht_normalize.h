// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Normalization of the Hadamard kernels: with SWZ_FHT_NORMALIZE every output is
// divided by sqrt(N), which makes the transform orthonormal. This is the form
// and the operator that FlexLLM uses for its rotation: one divider per lane.
#ifndef SWZ_KERNELS_FHT_NORMALIZE_H_
#define SWZ_KERNELS_FHT_NORMALIZE_H_

#include "fht.h"

constexpr double fht_sqrt_n(int log2n) {
  return (log2n % 2 ? 1.41421356237309504880 : 1.0) * static_cast<double>(1u << (log2n / 2));
}

// Output scaling as a policy for the iterative kernel.
struct FhtFinish {
  static float apply(float v) {
#pragma HLS inline
#ifdef SWZ_FHT_NORMALIZE
    return v / static_cast<float>(fht_sqrt_n(SWZ_LOG2N));
#else
    return v;
#endif
  }
};

// Output scaling as a process for the pipelined kernels.
inline void fht_normalize(fht_stream_t& in, fht_stream_t& out) {
  for (unsigned t = 0; t < SWZ_BEATS; t++) {
    SWIZZLE_PIPELINE
    const fht_beat_t x = in.read();
    fht_beat_t y;
    for (unsigned l = 0; l < SWZ_W; l++) {
#pragma HLS unroll
      y.lane[l] = x.lane[l] / static_cast<float>(fht_sqrt_n(SWZ_LOG2N));
    }
    out.write(y);
  }
}

#endif
