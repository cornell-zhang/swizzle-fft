// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

#include "fht_top.h"

static constexpr FHT_T kScale = static_cast<FHT_T>(FHT_SCALE);

void flexllm_dec_fht(fht_stream_t& in, fht_stream_t& out) {
  dec_FHT<FHT_T, FHT_PAR, FHT_N, FHT_LOG2N>(in, out, kScale);
}

void flexllm_pref_fht(fht_stream_t& in, fht_stream_t& out, int seq_len) {
  pref_FHT<FHT_T, FHT_PAR, FHT_N, FHT_LOG2N, FHT_MAX_SEQ>(in, out, seq_len, kScale);
}
