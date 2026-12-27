// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Standalone top functions around FlexLLM's Fast Hadamard Transform kernels.
//
//   FHT_LOG2N  log2 of the transform size        (FlexLLM R4 rotation: 13)
//   FHT_PAR    values per stream beat            (decode: 16 or 32; prefill: 8)
//   FHT_T      element type                      (FlexLLM: float)
//   FHT_SCALE  divisor applied to every output   (FlexLLM: sqrt(N))
#ifndef FLEXLLM_FHT_TOP_H_
#define FLEXLLM_FHT_TOP_H_

#include "FHT.h"

#ifndef FHT_LOG2N
#define FHT_LOG2N 13
#endif
#ifndef FHT_PAR
#define FHT_PAR 16
#endif
#ifndef FHT_T
#define FHT_T float
#endif
#ifndef FHT_MAX_SEQ
#define FHT_MAX_SEQ 1024
#endif

constexpr int FHT_N = 1 << FHT_LOG2N;

// sqrt(N) as a compile-time constant: 2^(n/2), times sqrt(2) for odd n.
// (Not a recursive constexpr function: Vitis HLS rejects recursion.)
constexpr double fht_sqrt_n(int log2n) {
  return (log2n % 2 ? 1.41421356237309504880 : 1.0) * static_cast<double>(1 << (log2n / 2));
}
#ifndef FHT_SCALE
#define FHT_SCALE fht_sqrt_n(FHT_LOG2N)
#endif

typedef hls::vector<FHT_T, FHT_PAR> fht_beat_t;
typedef hls::stream<fht_beat_t> fht_stream_t;

// Decode kernel: one N-point transform per call. A beat carries FHT_PAR
// elements of one vector; lane k of beat i is element k * (N / FHT_PAR) + i.
void flexllm_dec_fht(fht_stream_t& in, fht_stream_t& out);

// Prefill kernel: FHT_PAR independent transforms (tokens) per block of N beats.
// Lane k of beat i is element i of token k; seq_len is a multiple of FHT_PAR.
void flexllm_pref_fht(fht_stream_t& in, fht_stream_t& out, int seq_len);

#endif
