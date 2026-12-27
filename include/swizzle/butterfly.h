// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Butterfly policies for the pipelines.
//
// A policy names the element type and gives the butterfly of each site:
//   banked<LOG2N, LOG2W, STAGE, M>(a, b, cb, p, q)   constant-geometry stage, site M
//   stream<LOG2N, LOG2W, STAGE, M>(a, b, cb, p, q)   streaming stage with stride >= W
//   tail<LOG2N, LOG2W, STAGE, L>(a, b, cb, p, q)     streaming stage with stride < W,
//                                                    lower operand on lane L
// cb is the beat index within the transform at that stage. STAGE counts from 0
// (stride N/2) to LOG2N-1 (stride 1), the order of decimation in frequency.
// Every site is a separate template instance, so its constants (twiddle ROM,
// trivial-twiddle cases) are fixed at compile time.
#ifndef SWIZZLE_BUTTERFLY_H_
#define SWIZZLE_BUTTERFLY_H_

#include "common.h"

namespace swizzle {

// ------------------------------------------------------------------ arithmetic
// Floating-point additions use LUTs unless SWIZZLE_DSP_ADDSUB is defined.

inline float fadd(float a, float b) {
#pragma HLS inline
  float s = a + b;
#ifndef SWIZZLE_DSP_ADDSUB
#pragma HLS bind_op variable=s op=fadd impl=fabric
#endif
  return s;
}

inline float fsub(float a, float b) {
#pragma HLS inline
  float s = a - b;
#ifndef SWIZZLE_DSP_ADDSUB
#pragma HLS bind_op variable=s op=fsub impl=fabric
#endif
  return s;
}

// Floating-point multiplication. SWIZZLE_FMUL_IMPL selects the operator
// (fulldsp: 2 DSPs, the default maxdsp: 3 DSPs, meddsp, nodsp).
inline float fmul(float a, float b) {
#pragma HLS inline
  float p = a * b;
#ifdef SWIZZLE_FMUL_IMPL
  SWIZZLE_PRAGMA(HLS bind_op variable = p op = fmul impl = SWIZZLE_FMUL_IMPL)
#endif
  return p;
}

// ------------------------------------------------------- radix-2^K networks
//
// A radix-2^K site of a constant-geometry stage (pipeline_banked.h) takes the
// P = 2^K operands x[i] = A[u + i*N/P] of butterfly u and writes its results
// to positions P*u + r. It computes exactly the K radix-2 stages it replaces:
// a radix-2 DIF network on the P operands (slot r then holds output brev_K(r)
// of the P-point transform), followed for the FFT by the twiddle
// W_N^(e * brev_K(r)), where e is u with its low s bits cleared and s = STAGE
// is the index of the first radix-2 stage it replaces. The results stay in the
// order of the radix-2 pipeline, so the same output reordering applies.

namespace detail {

// In-place radix-2 DIF network on x[OFF .. OFF + 2^L). DifLevel does the first
// level: pairs (OFF + i, OFF + i + 2^(L-1)) for i = I, I-1, ..., 0.
template <typename OPS, int L, int OFF, int I>
struct DifLevel {
  template <typename T>
  static void run(T* x) {
#pragma HLS inline
    enum { H = 1 << (L - 1) };
    const T a = x[OFF + I];
    const T b = x[OFF + I + H];
    x[OFF + I] = OPS::add(a, b);
    x[OFF + I + H] = OPS::template rot<L, I>(OPS::sub(a, b));
    DifLevel<OPS, L, OFF, I - 1>::run(x);
  }
};

template <typename OPS, int L, int OFF>
struct DifLevel<OPS, L, OFF, -1> {
  template <typename T>
  static void run(T*) {}
};

template <typename OPS, int L, int OFF>
struct DifNetwork {
  template <typename T>
  static void run(T* x) {
#pragma HLS inline
    DifLevel<OPS, L, OFF, (1 << (L - 1)) - 1>::run(x);
    DifNetwork<OPS, L - 1, OFF>::run(x);
    DifNetwork<OPS, L - 1, OFF + (1 << (L - 1))>::run(x);
  }
};

template <typename OPS, int OFF>
struct DifNetwork<OPS, 0, OFF> {
  template <typename T>
  static void run(T*) {}
};

// Real operations of the Hadamard network (no rotations).
struct HadamardOps {
  static float add(float a, float b) {
#pragma HLS inline
    return fadd(a, b);
  }
  static float sub(float a, float b) {
#pragma HLS inline
    return fsub(a, b);
  }
  template <int L, int I>
  static float rot(float z) {
#pragma HLS inline
    return z;
  }
};

}  // namespace detail

// ------------------------------------------------------------------- Hadamard

struct Hadamard {
  typedef float value_type;

  // Radix-2^K site: K levels of sums and differences.
  template <int K, int LOG2N, int LOG2W, int STAGE, int M>
  static void site(const float in[1 << K], unsigned, float out[1 << K]) {
#pragma HLS inline
    float x[1 << K];
#pragma HLS array_partition variable=x type=complete
    for (int i = 0; i < (1 << K); i++) {
#pragma HLS unroll
      x[i] = in[i];
    }
    detail::DifNetwork<detail::HadamardOps, K, 0>::run(x);
    for (int i = 0; i < (1 << K); i++) {
#pragma HLS unroll
      out[i] = x[i];
    }
  }

  template <int LOG2N, int LOG2W, int STAGE, int M>
  static void banked(float a, float b, unsigned, float& p, float& q) {
#pragma HLS inline
    p = fadd(a, b);
    q = fsub(a, b);
  }
  template <int LOG2N, int LOG2W, int STAGE, int M>
  static void stream(float a, float b, unsigned, float& p, float& q) {
#pragma HLS inline
    p = fadd(a, b);
    q = fsub(a, b);
  }
  template <int LOG2N, int LOG2W, int STAGE, int L>
  static void tail(float a, float b, unsigned, float& p, float& q) {
#pragma HLS inline
    p = fadd(a, b);
    q = fsub(a, b);
  }
};

// ------------------------------------------------------------------------ FFT

namespace detail {

constexpr double kPi = 3.14159265358979323846264338327950288;

// Taylor series, accurate to double precision for |x| <= pi/4.
constexpr double sin_small(double x) {
  double term = x, sum = x;
  for (int k = 1; k <= 9; k++) {
    term *= -x * x / ((2 * k) * (2 * k + 1));
    sum += term;
  }
  return sum;
}

constexpr double cos_small(double x) {
  double term = 1.0, sum = 1.0;
  for (int k = 1; k <= 9; k++) {
    term *= -x * x / ((2 * k - 1) * (2 * k));
    sum += term;
  }
  return sum;
}

// cos and sin of 2*pi*e/N for 0 <= e < N/2, exact at multiples of pi/2.
constexpr double root_cos(int e, int log2n) {
  const int n = 1 << log2n;
  if (4 * e > n) return -root_cos(n / 2 - e, log2n);
  if (8 * e > n) return sin_small(2.0 * kPi * (n / 4.0 - e) / n);
  return cos_small(2.0 * kPi * e / n);
}

constexpr double root_sin(int e, int log2n) {
  const int n = 1 << log2n;
  if (4 * e > n) return root_sin(n / 2 - e, log2n);
  if (8 * e > n) return cos_small(2.0 * kPi * (n / 4.0 - e) / n);
  return sin_small(2.0 * kPi * e / n);
}

// Twiddle exponents e (the twiddle is exp(-2*pi*i*e/N)) of site m at beat cb.

// Constant geometry: butterfly j = cb*W/2 + m uses e = j with its low s bits cleared.
struct BankedExponent {
  static constexpr int at(int, int w, int s, int m, int cb) {
    return ((cb << (w - 1)) | m) & ~((1 << s) - 1);
  }
};

// Streaming stage s < n-w, after its transposition.
struct StreamExponent {
  static constexpr int at(int n, int w, int s, int m, int cb) {
    return (m | (((cb >> (n - w - 1)) & 1) << (w - 1)) |
            ((cb & ((1 << (n - 1 - s - w)) - 1)) << w))
           << s;
  }
};

// Streaming stage s >= n-w: the exponent depends on the lane only.
struct TailExponent {
  static constexpr int at(int n, int, int s, int lane, int) {
    return (lane & ((1 << (n - 1 - s)) - 1)) << s;
  }
};

enum TwiddleKind { kOne = 0, kOneOrMinusJ = 1, kGeneral = 2 };

template <typename EXP, int LOG2N, int LOG2W, int STAGE, int SITE>
struct SiteRom {
  enum { R = 1 << (LOG2N - LOG2W), N = 1 << LOG2N };
  float re[R];
  float im[R];
  bool minus_j[R];
  int kind;

  constexpr SiteRom() : re{}, im{}, minus_j{}, kind(kOne) {
    bool all_one = true, all_trivial = true;
    for (int c = 0; c < R; c++) {
      const int e = EXP::at(LOG2N, LOG2W, STAGE, SITE, c);
      re[c] = static_cast<float>(root_cos(e, LOG2N));
      im[c] = static_cast<float>(-root_sin(e, LOG2N));
      minus_j[c] = LOG2N >= 2 && e == N / 4;
      if (e != 0) all_one = false;
      if (e != 0 && !minus_j[c]) all_trivial = false;
    }
    kind = all_one ? kOne : (all_trivial ? kOneOrMinusJ : kGeneral);
  }
};

// Radix-2 decimation-in-frequency butterfly: p = a + b, q = (a - b) * twiddle.
template <typename EXP, int LOG2N, int LOG2W, int STAGE, int SITE>
inline void fft_site(const cfloat& a, const cfloat& b, unsigned cb, cfloat& p, cfloat& q) {
#pragma HLS inline
  static constexpr SiteRom<EXP, LOG2N, LOG2W, STAGE, SITE> rom{};
  p.re = fadd(a.re, b.re);
  p.im = fadd(a.im, b.im);
  const float dr = fsub(a.re, b.re);
  const float di = fsub(a.im, b.im);
  if (rom.kind == kOne) {
    q.re = dr;
    q.im = di;
  } else if (rom.kind == kOneOrMinusJ) {
    const bool mj = rom.minus_j[cb];           // multiply by -j: swap and negate
    q.re = mj ? di : dr;
    q.im = mj ? -dr : di;
  } else {
    const float wr = rom.re[cb];
    const float wi = rom.im[cb];
    q.re = fsub(fmul(dr, wr), fmul(di, wi));
    q.im = fadd(fmul(dr, wi), fmul(di, wr));
  }
}

// Complex FP32 operations of the FFT network. rot<L, I> multiplies by
// exp(-2*pi*i*I / 2^L) for L <= 3: 1, -j (swap and negate), and the eighth
// roots (1-j)/sqrt2 and -(1+j)/sqrt2 (two additions and two multiplications).
struct FftOps {
  static cfloat add(const cfloat& a, const cfloat& b) {
#pragma HLS inline
    cfloat s;
    s.re = fadd(a.re, b.re);
    s.im = fadd(a.im, b.im);
    return s;
  }
  static cfloat sub(const cfloat& a, const cfloat& b) {
#pragma HLS inline
    cfloat s;
    s.re = fsub(a.re, b.re);
    s.im = fsub(a.im, b.im);
    return s;
  }
  template <int L, int I>
  static cfloat rot(const cfloat& z) {
#pragma HLS inline
    static_assert(L >= 1 && L <= 3, "internal rotations are implemented up to radix 8");
    enum { E = I << (3 - L) };                     // eighths of a turn
    const float c = 0.70710678118654752440f;       // 1/sqrt(2)
    cfloat r;
    if (E == 0) {
      r = z;
    } else if (E == 2) {                           // -j
      r.re = z.im;
      r.im = -z.re;
    } else if (E == 1) {                           // (1-j)/sqrt2
      r.re = fmul(fadd(z.re, z.im), c);
      r.im = fmul(fsub(z.im, z.re), c);
    } else {                                       // E == 3: -(1+j)/sqrt2
      r.re = fmul(fsub(z.im, z.re), c);
      r.im = fmul(fadd(z.re, z.im), -c);
    }
    return r;
  }
};

// Twiddle exponent of slot r of site m at beat cb of a radix-2^k stage that
// starts at radix-2 stage s, reduced mod N.
constexpr int radix_exponent(int n, int w, int k, int s, int m, int cb, int r) {
  return static_cast<int>(
      (static_cast<unsigned>(((cb << (w - k)) | m) & ~((1 << s) - 1)) * bit_reverse(r, k)) &
      ((1u << n) - 1));
}

enum RadixTwiddleKind { kRadixOne = 0, kRadixQuarter = 1, kRadixGeneral = 2 };

// Twiddles of one output slot of one site for every beat of a transform.
// kRadixOne: always 1. kRadixQuarter: always a power of -j (quad[cb]), which
// needs no multiplier. kRadixGeneral: cos/sin ROM and a complex multiplier.
template <int LOG2N, int LOG2W, int K, int STAGE, int SITE, int SLOT>
struct RadixRom {
  enum { R = 1 << (LOG2N - LOG2W), N = 1 << LOG2N, Q = N >= 4 ? N / 4 : 1 };
  float re[R];
  float im[R];
  unsigned char quad[R];
  int kind;

  constexpr RadixRom() : re{}, im{}, quad{}, kind(kRadixOne) {
    bool all_one = true, all_quarter = N >= 4;
    for (int c = 0; c < R; c++) {
      const int e = radix_exponent(LOG2N, LOG2W, K, STAGE, SITE, c, SLOT);
      const bool upper = 2 * e >= N;               // W^e = -W^(e - N/2)
      const int h = upper ? e - N / 2 : e;
      re[c] = static_cast<float>(upper ? -root_cos(h, LOG2N) : root_cos(h, LOG2N));
      im[c] = static_cast<float>(upper ? root_sin(h, LOG2N) : -root_sin(h, LOG2N));
      quad[c] = static_cast<unsigned char>((e / Q) & 3);
      if (e != 0) all_one = false;
      if (e % Q != 0) all_quarter = false;
    }
    kind = all_one ? kRadixOne : (all_quarter ? kRadixQuarter : kRadixGeneral);
  }
};

template <int LOG2N, int LOG2W, int K, int STAGE, int SITE, int SLOT>
inline cfloat radix_twiddle(const cfloat& d, unsigned cb) {
#pragma HLS inline
  static constexpr RadixRom<LOG2N, LOG2W, K, STAGE, SITE, SLOT> rom{};
  cfloat r;
  if (rom.kind == kRadixOne) {
    r = d;
  } else if (rom.kind == kRadixQuarter) {          // multiply by (-j)^q
    const unsigned q = rom.quad[cb];
    const float a = (q & 1u) ? d.im : d.re;
    const float b = (q & 1u) ? d.re : d.im;
    r.re = (q & 2u) ? -a : a;
    r.im = (q == 1u || q == 2u) ? -b : b;
  } else {
    const float wr = rom.re[cb];
    const float wi = rom.im[cb];
    r.re = fsub(fmul(d.re, wr), fmul(d.im, wi));
    r.im = fadd(fmul(d.re, wi), fmul(d.im, wr));
  }
  return r;
}

// Slots SLOT, SLOT-1, ..., 1 of a site get their twiddles. Slot 0 has none.
template <int LOG2N, int LOG2W, int K, int STAGE, int SITE, int SLOT>
struct RadixTwiddles {
  static void run(const cfloat* x, unsigned cb, cfloat* y) {
#pragma HLS inline
    y[SLOT] = radix_twiddle<LOG2N, LOG2W, K, STAGE, SITE, SLOT>(x[SLOT], cb);
    RadixTwiddles<LOG2N, LOG2W, K, STAGE, SITE, SLOT - 1>::run(x, cb, y);
  }
};

template <int LOG2N, int LOG2W, int K, int STAGE, int SITE>
struct RadixTwiddles<LOG2N, LOG2W, K, STAGE, SITE, 0> {
  static void run(const cfloat* x, unsigned, cfloat* y) {
#pragma HLS inline
    y[0] = x[0];
  }
};

}  // namespace detail

// Forward FFT, unnormalized. Results are in bit-reversed order with respect to
// the element index that the pipeline assigns (see the pipeline headers).
struct Fft {
  typedef cfloat value_type;

  // Radix-2^K site (K <= 3): DIF network, then one twiddle per output slot.
  template <int K, int LOG2N, int LOG2W, int STAGE, int M>
  static void site(const cfloat in[1 << K], unsigned cb, cfloat out[1 << K]) {
#pragma HLS inline
    cfloat x[1 << K];
#pragma HLS array_partition variable=x type=complete
    for (int i = 0; i < (1 << K); i++) {
#pragma HLS unroll
      x[i] = in[i];
    }
    detail::DifNetwork<detail::FftOps, K, 0>::run(x);
    detail::RadixTwiddles<LOG2N, LOG2W, K, STAGE, M, (1 << K) - 1>::run(x, cb, out);
  }

  template <int LOG2N, int LOG2W, int STAGE, int M>
  static void banked(const cfloat& a, const cfloat& b, unsigned cb, cfloat& p, cfloat& q) {
#pragma HLS inline
    detail::fft_site<detail::BankedExponent, LOG2N, LOG2W, STAGE, M>(a, b, cb, p, q);
  }
  template <int LOG2N, int LOG2W, int STAGE, int M>
  static void stream(const cfloat& a, const cfloat& b, unsigned cb, cfloat& p, cfloat& q) {
#pragma HLS inline
    detail::fft_site<detail::StreamExponent, LOG2N, LOG2W, STAGE, M>(a, b, cb, p, q);
  }
  template <int LOG2N, int LOG2W, int STAGE, int L>
  static void tail(const cfloat& a, const cfloat& b, unsigned, cfloat& p, cfloat& q) {
#pragma HLS inline
    detail::fft_site<detail::TailExponent, LOG2N, LOG2W, STAGE, L>(a, b, 0, p, q);
  }
};

}  // namespace swizzle

#endif
