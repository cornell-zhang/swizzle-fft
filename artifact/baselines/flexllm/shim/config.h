// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Stand-in for FlexLLM's Modules/config.h, so that Modules/FHT.h builds as a
// standalone Vitis HLS kernel without TAPA or the rest of the FlexLLM library.
#ifndef FLEXLLM_FHT_SHIM_CONFIG_H_
#define FLEXLLM_FHT_SHIM_CONFIG_H_

#include <hls_stream.h>
#include <hls_vector.h>

// FHT.h uses only the blocking read() and write() of TAPA streams.
namespace tapa {
template <typename T> using istream = hls::stream<T>;
template <typename T> using ostream = hls::stream<T>;
}  // namespace tapa

// Defaults of FHT.h's template parameters (Llama-3.2 1B in FlexLLM). The
// wrappers in fht_top.cpp pass every parameter explicitly.
#define HIDDEN_DIM 2048
#define log2_HIDDEN_DIM 11
#define INTER_DIM 8192
#define log2_INTER_DIM 13
#define MAX_PRE_SEQ_LEN 1024

#endif
