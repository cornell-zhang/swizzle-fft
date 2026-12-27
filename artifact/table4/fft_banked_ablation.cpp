// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// fft_banked (kernels/fft_banked.cpp) with the stage buffer of the ablation
// study that -DSWZ_ABLATION=nooverlap|runtimewrite|cyclic selects (ablation.h).
#include "ablation.h"
#include "fft.h"
#include "swizzle/butterfly.h"
#include "swizzle/pipeline_banked.h"
#include "swizzle/reorder.h"

#define SWZ_ABL_nooverlap swizzle::ablation::NoOverlapBuffer
#define SWZ_ABL_runtimewrite swizzle::ablation::RuntimeWriteBuffer
#define SWZ_ABL_cyclic swizzle::ablation::CyclicPairBuffer
#define SWZ_ABL_PASTE(a, b) a##b
#define SWZ_ABL_BUFFER(x) SWZ_ABL_PASTE(SWZ_ABL_, x)

void fft_banked(fft_stream_t& in, fft_stream_t& out) {
#pragma HLS dataflow
  fft_stream_t bit_reversed;
#pragma HLS stream variable=bit_reversed depth=8
  swizzle::banked_pipeline_with<SWZ_ABL_BUFFER(SWZ_ABLATION), swizzle::Fft, SWZ_LOG2N, SWZ_LOG2W,
                                SWZ_BATCH>(in, bit_reversed);
  swizzle::bitrev_reorder<swizzle::cfloat, SWZ_LOG2N, SWZ_LOG2W, swizzle::IdentityOrder,
                          SWZ_BEATS>(bit_reversed, out);
}
