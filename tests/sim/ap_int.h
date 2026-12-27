// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Minimal stand-in for Vitis HLS's ap_int.h, for functional checks with a
// plain C++ compiler. Values are kept in 64 bits and wrapped to the declared
// width on construction, which matches ap_int for the expressions this library
// uses (every result is assigned to a declared width before it is compared or
// reused). Not used by Vitis HLS, which ships the real header.
#ifndef SWIZZLE_SIM_AP_INT_H_
#define SWIZZLE_SIM_AP_INT_H_

template <int W>
class ap_int;

template <int W>
class ap_uint {
 public:
  ap_uint() : v_(0) {}
  ap_uint(unsigned long long x) : v_(W >= 64 ? x : (x & ((1ULL << W) - 1))) {}
  template <int W2>
  ap_uint(const ap_uint<W2>& o) : ap_uint(static_cast<unsigned long long>(o)) {}
  template <int W2>
  ap_uint(const ap_int<W2>& o)
      : ap_uint(static_cast<unsigned long long>(static_cast<long long>(o))) {}
  operator unsigned long long() const { return v_; }

 private:
  unsigned long long v_;
};

template <int W>
class ap_int {
 public:
  ap_int() : v_(0) {}
  ap_int(long long x) : v_(wrap(x)) {}
  template <int W2>
  ap_int(const ap_int<W2>& o) : ap_int(static_cast<long long>(o)) {}
  template <int W2>
  ap_int(const ap_uint<W2>& o)
      : ap_int(static_cast<long long>(static_cast<unsigned long long>(o))) {}
  operator long long() const { return v_; }

 private:
  static long long wrap(long long x) {
    if (W >= 64) return x;
    const unsigned long long m = (1ULL << W) - 1;
    const unsigned long long u = static_cast<unsigned long long>(x) & m;
    return (u >> (W - 1)) ? static_cast<long long>(u | ~m) : static_cast<long long>(u);
  }
  long long v_;
};

#endif
