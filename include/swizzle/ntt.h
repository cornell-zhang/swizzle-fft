// Copyright SwizzleFFT authors.
// SPDX-License-Identifier: MIT

// Butterfly policy for a negacyclic number-theoretic transform.
//
// Ntt<Q, PSI> computes X[i] = sum_j a[j] * psi^((2i+1)*j) mod Q for a prime
// Q = k*2^m + 1 below 2^32 with k < 2^m. It uses Cooley-Tukey butterflies and
// the twiddle table psi^bitrev(.) (the forward transform of Longa and Naehrig).
// The results are in bit-reversed order with respect to the element index that the
// pipeline assigns, as for the Fft policy. PSI is a primitive 2N-th root of
// unity. With PSI = 0 it is derived from the smallest quadratic non-residue.
//
// Modular multiplication is one K x K product followed by two rounds of the
// shift-and-add reduction C -> k*(C mod 2^m) - (C >> m), which multiplies by k
// modulo Q. The factor k^2 is folded into the twiddle ROMs. Every site has its
// own ROM, indexed by the butterfly group, so its depth is the number of
// distinct twiddles of that site.
#ifndef SWIZZLE_NTT_H_
#define SWIZZLE_NTT_H_

#include <ap_int.h>

#include "common.h"

namespace swizzle {
namespace ntt_detail {

typedef unsigned long long u64;

constexpr u64 mulmod(u64 a, u64 b, u64 q) { return (a * b) % q; }   // q < 2^32

constexpr u64 powmod(u64 a, u64 e, u64 q) {
  u64 r = 1;
  a %= q;
  while (e) {
    if (e & 1) r = mulmod(r, a, q);
    a = mulmod(a, a, q);
    e >>= 1;
  }
  return r;
}

constexpr int bit_width(u64 x) {
  int n = 0;
  while (x) {
    n++;
    x >>= 1;
  }
  return n;
}

constexpr int trailing_zeros(u64 x) {
  int n = 0;
  while (!(x & 1)) {
    n++;
    x >>= 1;
  }
  return n;
}

// A primitive 2N-th root of unity: x^((q-1)/2N) for the smallest non-residue x.
constexpr u64 default_psi(u64 q, int log2n) {
  u64 x = 2;
  while (powmod(x, (q - 1) / 2, q) != q - 1) x++;
  return powmod(x, (q - 1) >> (log2n + 1), q);
}

// Twiddle addressing: which ROM entry a site reads at beat cb, and which
// twiddle index 2^s + group that entry holds.

// Constant geometry: butterfly j = cb*W/2 + m belongs to group j mod 2^s.
struct BankedAddr {
  static constexpr int depth_log2(int, int w, int s) { return s > w - 1 ? s - (w - 1) : 0; }
  static unsigned addr(int n, int w, int s, unsigned cb) {
#pragma HLS inline
    return cb & ((1u << depth_log2(n, w, s)) - 1);
  }
  static constexpr u64 index(int, int w, int s, int m, u64 a) {
    return (1ULL << s) + (((a << (w - 1)) | m) & ((1ULL << s) - 1));
  }
};

// Streaming stage s < n-w: all sites of a beat share the group.
struct StreamAddr {
  static constexpr int depth_log2(int, int, int s) { return s; }
  static unsigned addr(int n, int w, int s, unsigned cb) {
#pragma HLS inline
    return (cb >> (n - w - 1 - s)) & ((1u << s) - 1);
  }
  static constexpr u64 index(int, int, int s, int, u64 a) { return (1ULL << s) + a; }
};

// Streaming stage s >= n-w: the group is the beat's element index without its
// lane bits, followed by the lane bits above the paired bit.
struct TailAddr {
  static constexpr int depth_log2(int n, int w, int) { return n - w; }
  static unsigned addr(int n, int w, int, unsigned cb) {
#pragma HLS inline
    const int bits = n - w;     // the beat index rotated left by one
    return bits <= 1 ? cb : (((cb << 1) | (cb >> (bits - 1))) & ((1u << bits) - 1u));
  }
  static constexpr u64 index(int n, int w, int s, int lane, u64 a) {
    return (1ULL << s) + ((a << (s - (n - w))) | (static_cast<u64>(lane) >> (n - s)));
  }
};

}  // namespace ntt_detail

template <unsigned long long Q, unsigned long long PSI = 0>
struct Ntt {
  typedef ntt_detail::u64 u64;
  enum : int {
    K = ntt_detail::bit_width(Q),             // coefficient width
    M = ntt_detail::trailing_zeros(Q - 1)     // Q = KC * 2^M + 1
  };
  static_assert(Q < (1ULL << 32) && Q > 2, "the modulus must be a prime below 2^32");
  static_assert(((Q - 1) >> M) < (1ULL << M),
                "the reduction needs a modulus Q = k*2^m + 1 with k < 2^m");
  typedef ap_uint<K> value_type;

  static constexpr u64 kc() { return (Q - 1) >> M; }
  static constexpr u64 psi(int log2n) {
    return PSI ? PSI : ntt_detail::default_psi(Q, log2n);
  }
  // k^-2 mod Q: the reduction below multiplies by k^2, the ROMs compensate.
  static constexpr u64 scale() {
    return ntt_detail::powmod(ntt_detail::powmod(kc(), Q - 2, Q), 2, Q);
  }

  // b * w * k^2 mod Q for b, w below Q.
  static value_type mulred(value_type b, value_type w) {
#pragma HLS inline
    const ap_uint<2 * K> z = static_cast<u64>(b) * static_cast<u64>(w);
    const ap_uint<M> z0 = z;
    const ap_uint<2 * K - M> z1 = z >> M;
    const ap_int<2 * K - M + 2> f1 = kc() * z0 - z1;          // = k*z mod Q
    const ap_uint<M> c0 = f1;
    const ap_int<2 * K - 2 * M + 2> c1 = f1 >> M;
    const ap_int<K + 2> f2 = kc() * c0 - c1;                  // = k^2*z mod Q, in (-Q, 2Q)
    const ap_int<K + 2> lo = f2 + static_cast<long long>(Q);
    const ap_int<K + 2> hi = f2 - static_cast<long long>(Q);
    return f2 < 0 ? value_type(lo) : (hi >= 0 ? value_type(hi) : value_type(f2));
  }

  // Cooley-Tukey butterfly: p = a + b*w, q = a - b*w (mod Q).
  static void butterfly(value_type a, value_type b, value_type w, value_type& p, value_type& q) {
#pragma HLS inline
    const value_type t = mulred(b, w);
    const ap_uint<K + 1> sum = static_cast<u64>(a) + static_cast<u64>(t);
    const ap_int<K + 2> sum_q = sum - static_cast<long long>(Q);
    const ap_int<K + 1> diff = static_cast<long long>(a) - static_cast<long long>(t);
    const ap_int<K + 2> diff_q = diff + static_cast<long long>(Q);
    p = sum_q >= 0 ? value_type(sum_q) : value_type(sum);
    q = diff < 0 ? value_type(diff_q) : value_type(diff);
  }

  template <typename ADDR, int LOG2N, int LOG2W, int STAGE, int SITE>
  struct Rom {
    enum : unsigned { DEPTH = 1u << ADDR::depth_log2(LOG2N, LOG2W, STAGE) };
    unsigned tab[DEPTH];
    constexpr Rom() : tab{} {
      const u64 root = psi(LOG2N);
      const u64 k_inv2 = scale();
      for (unsigned a = 0; a < DEPTH; a++) {
        // psi^bitrev(index) * k^-2 mod Q
        const unsigned index = static_cast<unsigned>(ADDR::index(LOG2N, LOG2W, STAGE, SITE, a));
        tab[a] = static_cast<unsigned>(ntt_detail::mulmod(
            ntt_detail::powmod(root, bit_reverse(index, LOG2N), Q), k_inv2, Q));
      }
    }
  };

  template <typename ADDR, int LOG2N, int LOG2W, int STAGE, int SITE>
  static void site(value_type a, value_type b, unsigned cb, value_type& p, value_type& q) {
#pragma HLS inline
    static_assert(ntt_detail::powmod(psi(LOG2N), 1ULL << LOG2N, Q) == Q - 1,
                  "PSI is not a primitive 2N-th root of unity modulo Q");
    static constexpr Rom<ADDR, LOG2N, LOG2W, STAGE, SITE> rom{};
    const value_type w = rom.tab[ADDR::addr(LOG2N, LOG2W, STAGE, cb)];
    butterfly(a, b, w, p, q);
  }

  template <int LOG2N, int LOG2W, int STAGE, int M_>
  static void banked(value_type a, value_type b, unsigned cb, value_type& p, value_type& q) {
#pragma HLS inline
    site<ntt_detail::BankedAddr, LOG2N, LOG2W, STAGE, M_>(a, b, cb, p, q);
  }
  template <int LOG2N, int LOG2W, int STAGE, int M_>
  static void stream(value_type a, value_type b, unsigned cb, value_type& p, value_type& q) {
#pragma HLS inline
    site<ntt_detail::StreamAddr, LOG2N, LOG2W, STAGE, M_>(a, b, cb, p, q);
  }
  template <int LOG2N, int LOG2W, int STAGE, int L>
  static void tail(value_type a, value_type b, unsigned cb, value_type& p, value_type& q) {
#pragma HLS inline
    site<ntt_detail::TailAddr, LOG2N, LOG2W, STAGE, L>(a, b, cb, p, q);
  }
};

}  // namespace swizzle

#endif
