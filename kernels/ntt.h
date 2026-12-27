// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Negacyclic number-theoretic transform kernels over Z_Q, Q = SWZ_Q.
//
// Input: lane l of beat t holds coefficient t*W + l. Output: lane l of beat t
// holds the value at position t*W + l of the in-place Cooley-Tukey transform,
// i.e. the results in bit-reversed order (the order of the forward transforms
// of the Kyber and Dilithium reference code).
//   ntt_banked  constant-geometry pipeline of banked XOR-swizzled buffers.
//   ntt_stream  transposition pipeline followed by a beat reorder.
// One call consumes and produces SWZ_BATCH transforms.
#ifndef SWZ_KERNELS_NTT_H_
#define SWZ_KERNELS_NTT_H_

#include "config.h"
#include "swizzle/common.h"
#include "swizzle/ntt.h"

#ifndef SWZ_Q
#define SWZ_Q 8380417ULL
#endif

typedef swizzle::Ntt<SWZ_Q> ntt_policy_t;
typedef ntt_policy_t::value_type ntt_coef_t;
typedef swizzle::Beat<ntt_coef_t, 1 << SWZ_LOG2W> ntt_beat_t;
typedef hls::stream<ntt_beat_t> ntt_stream_t;

void ntt_banked(ntt_stream_t& in, ntt_stream_t& out);
void ntt_stream(ntt_stream_t& in, ntt_stream_t& out);

#endif
