// Copyright SwizzleFFT authors.
// SPDX-License-Identifier: MIT

#include "ntt.h"
#include "swizzle/pipeline_banked.h"

#if SWZ_RADIX != 2
#error "ntt_banked supports radix 2 only (docs/radix.md)"
#endif

void ntt_banked(ntt_stream_t& in, ntt_stream_t& out) {
#pragma HLS dataflow
  swizzle::banked_pipeline<ntt_policy_t, SWZ_LOG2N, SWZ_LOG2W, SWZ_BATCH>(in, out);
}
