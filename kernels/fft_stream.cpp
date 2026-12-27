// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

#include "fft.h"
#include "swizzle/butterfly.h"
#include "swizzle/pipeline_stream.h"
#include "swizzle/reorder.h"
#include "swizzle/stream_radix.h"

// SWZ_RADIX = 4 or 8 (or SWZ_STREAM_PLAN with SWZ_RADIX = 2) builds the
// radix-2^K streaming pipeline (stream_radix.h). It has natural-order output only.
#if SWZ_RADIX != 2 || defined(SWZ_STREAM_PLAN)
#define SWZ_STREAM_RADIX_PIPELINE 1
#ifndef SWZ_NATURAL_ORDER
#error "the radix-2^K streaming pipeline needs SWZ_NATURAL_ORDER"
#endif
#endif

void fft_stream(fft_stream_t& in, fft_stream_t& out) {
#pragma HLS dataflow
  fft_stream_t unordered;
#pragma HLS stream variable=unordered depth=8
#ifdef SWZ_STREAM_RADIX_PIPELINE
  typedef swizzle::Radix<SWZ_RADIX> Plan;
  swizzle::stream_radix_pipeline<swizzle::Fft, SWZ_LOG2N, SWZ_LOG2W, SWZ_BATCH, Plan>(in, unordered);
  swizzle::bitrev_reorder<swizzle::cfloat, SWZ_LOG2N, SWZ_LOG2W,
                          swizzle::StreamRadixOrder<SWZ_LOG2N, SWZ_LOG2W, Plan>, SWZ_BEATS>(
      unordered, out);
#else
  swizzle::stream_pipeline<swizzle::Fft, SWZ_LOG2N, SWZ_LOG2W, SWZ_BATCH>(in, unordered);
#ifdef SWZ_NATURAL_ORDER
  swizzle::bitrev_reorder<swizzle::cfloat, SWZ_LOG2N, SWZ_LOG2W, swizzle::StreamOrder,
                          SWZ_BEATS>(unordered, out);
#else
  swizzle::beat_reorder<swizzle::cfloat, SWZ_LOG2N, SWZ_LOG2W, swizzle::StreamBitrevOrder,
                        SWZ_BEATS>(unordered, out);
#endif
#endif
}
