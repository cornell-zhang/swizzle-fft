// Copyright SwizzleFFT authors.
// SPDX-License-Identifier: MIT

#include "fht.h"
#include "fht_normalize.h"
#include "swizzle/butterfly.h"
#include "swizzle/pipeline_stream.h"
#include "swizzle/reorder.h"

#if SWZ_RADIX != 2
#error "fht_stream supports radix 2 only (docs/radix.md)"
#endif

void fht_stream(fht_stream_t& in, fht_stream_t& out) {
#pragma HLS dataflow
  fht_stream_t unordered;
#pragma HLS stream variable=unordered depth=8
  swizzle::stream_pipeline<swizzle::Hadamard, SWZ_LOG2N, SWZ_LOG2W, SWZ_BATCH>(in, unordered);
#ifdef SWZ_FHT_NORMALIZE
  fht_stream_t raw;
#pragma HLS stream variable=raw depth=8
  swizzle::beat_reorder<float, SWZ_LOG2N, SWZ_LOG2W, swizzle::StreamOrder, SWZ_BEATS>(
      unordered, raw);
  fht_normalize(raw, out);
#else
  swizzle::beat_reorder<float, SWZ_LOG2N, SWZ_LOG2W, swizzle::StreamOrder, SWZ_BEATS>(
      unordered, out);
#endif
}
