// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Complex FP32 forward FFT kernels (unnormalized), radix SWZ_RADIX.
//
// Input: lane l of beat t holds sample t*W + l of the current transform.
//   fft_banked  constant-geometry pipeline of banked XOR-swizzled buffers.
//               Output in natural order: lane l of beat c is bin c*W + l.
//   fft_stream  transposition pipeline. By default lane l streams the block of
//               bins bitrev(l)*N/W .. bitrev(l)*N/W + N/W-1 in order. With
//               SWZ_NATURAL_ORDER the output is as for fft_banked.
// One call consumes and produces SWZ_BATCH transforms.
#ifndef SWZ_KERNELS_FFT_H_
#define SWZ_KERNELS_FFT_H_

#include "config.h"
#include "swizzle/common.h"

typedef swizzle::Beat<swizzle::cfloat, 1 << SWZ_LOG2W> fft_beat_t;
typedef hls::stream<fft_beat_t> fft_stream_t;

void fft_banked(fft_stream_t& in, fft_stream_t& out);
void fft_stream(fft_stream_t& in, fft_stream_t& out);

#endif
