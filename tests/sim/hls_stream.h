// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Minimal stand-in for Vitis HLS's hls::stream, for functional checks with a
// plain C++ compiler. Not used by Vitis HLS, which ships the real header.
#ifndef SWIZZLE_SIM_HLS_STREAM_H_
#define SWIZZLE_SIM_HLS_STREAM_H_

#include <cassert>
#include <deque>

namespace hls {
template <typename T>
class stream {
 public:
  stream() {}
  explicit stream(const char*) {}
  T read() {
    assert(!q_.empty());
    T v = q_.front();
    q_.pop_front();
    return v;
  }
  void write(const T& v) { q_.push_back(v); }
  bool empty() const { return q_.empty(); }

 private:
  std::deque<T> q_;
};
}  // namespace hls

#endif
