// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Radix plans shared by the banked and streaming pipelines.
//
// A plan lists the radix of every stage, first stage first. Radix<P> uses
// radix P throughout and lets the last stage take the remaining factor
// (Radix<8> for N = 1024 is Stages<8, 8, 8, 2>). PlanOf turns a plan into
// detail::KList<K...> with radix 2^K per stage.
#ifndef SWIZZLE_PLAN_H_
#define SWIZZLE_PLAN_H_

namespace swizzle {

// The plan of a pipeline: the radix of every stage, first to last.
template <int... RADICES>
struct Stages {};

// Radix P in every stage. When log2(N) is not a multiple of log2(P), the last
// stage takes the remaining factor (Radix<8> for N = 1024 is Stages<8, 8, 8, 2>).
template <int RADIX>
struct Radix {};

namespace detail {

constexpr int exact_log2(int r) { return r <= 1 ? 0 : 1 + exact_log2(r / 2); }

template <int... KS>
struct KList {};

template <int K, int LEFT, int... KS>
struct UniformPlan {
  enum { NEXT = LEFT >= K ? K : LEFT };
  typedef typename UniformPlan<K, LEFT - NEXT, KS..., NEXT>::type type;
};

template <int K, int... KS>
struct UniformPlan<K, 0, KS...> {
  typedef KList<KS...> type;
};

template <typename PLAN, int LOG2N>
struct PlanOf;

template <int RADIX, int LOG2N>
struct PlanOf<Radix<RADIX>, LOG2N> {
  static_assert(RADIX >= 2 && (RADIX & (RADIX - 1)) == 0, "the radix must be a power of two");
  typedef typename UniformPlan<exact_log2(RADIX), LOG2N>::type type;
};

template <int... RADICES, int LOG2N>
struct PlanOf<Stages<RADICES...>, LOG2N> {
  typedef KList<exact_log2(RADICES)...> type;
};

template <typename KL>
struct KSum;

template <>
struct KSum<KList<> > {
  enum { value = 0 };
};

template <int K, int... KS>
struct KSum<KList<K, KS...> > {
  enum { value = K + KSum<KList<KS...> >::value };
};

template <int... RADICES>
struct AllPowersOfTwo;

template <>
struct AllPowersOfTwo<> {
  enum { value = 1 };
};

template <int R, int... RS>
struct AllPowersOfTwo<R, RS...> {
  enum { value = R >= 2 && (R & (R - 1)) == 0 && AllPowersOfTwo<RS...>::value };
};

template <typename PLAN>
struct PlanValid {
  enum { value = 1 };
};

template <int... RADICES>
struct PlanValid<Stages<RADICES...> > {
  enum { value = AllPowersOfTwo<RADICES...>::value };
};

}  // namespace detail

}  // namespace swizzle

#endif
