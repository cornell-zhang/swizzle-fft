// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// FP32 Walsh-Hadamard transform kernels in natural order.
//
// Input and output: lane l of beat t holds element t*W + l. The transform is
// invariant under relabeling index bits, so the kernels equally serve streams
// in which lane k of beat i holds element k*N/W + i (FlexLLM's convention).
//   fht_banked  constant-geometry pipeline of banked XOR-swizzled buffers.
//   fht_stream  transposition pipeline followed by a beat reorder.
//   fht_iter    iterative design: one row of SWZ_W butterflies reused for all
//               stages on one banked XOR-swizzled buffer (needs N >= 4*SWZ_W).
// One call consumes and produces SWZ_BATCH transforms. With SWZ_FHT_NORMALIZE
// the outputs are scaled by 1/sqrt(N).
#ifndef SWZ_KERNELS_FHT_H_
#define SWZ_KERNELS_FHT_H_

#include "config.h"
#include "swizzle/common.h"

typedef swizzle::Beat<float, 1 << SWZ_LOG2W> fht_beat_t;
typedef hls::stream<fht_beat_t> fht_stream_t;

void fht_banked(fht_stream_t& in, fht_stream_t& out);
void fht_stream(fht_stream_t& in, fht_stream_t& out);
void fht_iter(fht_stream_t& in, fht_stream_t& out);

#endif
