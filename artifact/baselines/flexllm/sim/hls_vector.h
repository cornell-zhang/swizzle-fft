// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Minimal stand-in for Vitis HLS's hls::vector, for functional checks with a
// plain C++ compiler. Not used by Vitis HLS, which ships the real header.
#ifndef FHT_SIM_HLS_VECTOR_H_
#define FHT_SIM_HLS_VECTOR_H_

#include <cstddef>

namespace hls {
template <typename T, std::size_t N>
class vector {
 public:
  vector() {}
  vector(const T& v) {
    for (std::size_t i = 0; i < N; i++) data_[i] = v;
  }
  T& operator[](std::size_t i) { return data_[i]; }
  const T& operator[](std::size_t i) const { return data_[i]; }

 private:
  T data_[N];
};
}  // namespace hls

#endif
