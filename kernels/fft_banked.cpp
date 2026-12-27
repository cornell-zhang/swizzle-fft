// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

#include "fft.h"
#include "swizzle/butterfly.h"
#include "swizzle/pipeline_banked.h"
#include "swizzle/reorder.h"

void fft_banked(fft_stream_t& in, fft_stream_t& out) {
#pragma HLS dataflow
  fft_stream_t bit_reversed;
#pragma HLS stream variable=bit_reversed depth=8
#if SWZ_RADIX == 2
  swizzle::banked_pipeline<swizzle::Fft, SWZ_LOG2N, SWZ_LOG2W, SWZ_BATCH>(in, bit_reversed);
#else
  swizzle::banked_pipeline<swizzle::Fft, SWZ_LOG2N, SWZ_LOG2W, SWZ_BATCH,
                           swizzle::Radix<SWZ_RADIX> >(in, bit_reversed);
#endif
  swizzle::bitrev_reorder<swizzle::cfloat, SWZ_LOG2N, SWZ_LOG2W, swizzle::IdentityOrder,
                          SWZ_BEATS>(bit_reversed, out);
}
