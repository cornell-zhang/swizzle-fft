// Copyright SwizzleFFT authors.
// SPDX-License-Identifier: MIT

#include "ntt.h"
#include "swizzle/pipeline_stream.h"
#include "swizzle/reorder.h"

#if SWZ_RADIX != 2
#error "ntt_stream supports radix 2 only (docs/radix.md)"
#endif

void ntt_stream(ntt_stream_t& in, ntt_stream_t& out) {
#pragma HLS dataflow
  ntt_stream_t unordered;
#pragma HLS stream variable=unordered depth=8
  swizzle::stream_pipeline<ntt_policy_t, SWZ_LOG2N, SWZ_LOG2W, SWZ_BATCH>(in, unordered);
  swizzle::beat_reorder<ntt_coef_t, SWZ_LOG2N, SWZ_LOG2W, swizzle::StreamOrder, SWZ_BEATS>(
      unordered, out);
}
