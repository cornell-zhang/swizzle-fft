// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

#include "ntt.h"
#include "swizzle/pipeline_banked.h"

void ntt_banked(ntt_stream_t& in, ntt_stream_t& out) {
#pragma HLS dataflow
  swizzle::banked_pipeline<ntt_policy_t, SWZ_LOG2N, SWZ_LOG2W, SWZ_BATCH>(in, out);
}
