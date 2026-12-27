// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

#include "fht.h"
#include "fht_normalize.h"
#include "swizzle/butterfly.h"
#include "swizzle/pipeline_banked.h"

#if SWZ_RADIX == 2
#define SWZ_FHT_PIPELINE(in, out) \
  swizzle::banked_pipeline<swizzle::Hadamard, SWZ_LOG2N, SWZ_LOG2W, SWZ_BATCH>(in, out)
#else
#define SWZ_FHT_PIPELINE(in, out)                                                  \
  swizzle::banked_pipeline<swizzle::Hadamard, SWZ_LOG2N, SWZ_LOG2W, SWZ_BATCH, \
                           swizzle::Radix<SWZ_RADIX> >(in, out)
#endif

void fht_banked(fht_stream_t& in, fht_stream_t& out) {
#pragma HLS dataflow
#ifdef SWZ_FHT_NORMALIZE
  fht_stream_t raw;
#pragma HLS stream variable=raw depth=8
  SWZ_FHT_PIPELINE(in, raw);
  fht_normalize(raw, out);
#else
  SWZ_FHT_PIPELINE(in, out);
#endif
}
