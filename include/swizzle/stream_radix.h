// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Streaming pipeline with radix-2^K stages (transpositions and in-place sites).
//
// A radix-2^K stage computes the K radix-2 decimation-in-frequency stages on
// index bits b0 = n-1-s, ..., b0-K+1 (s is its first radix-2 stage) in one
// step. It needs the P = 2^K operands of every butterfly in one beat, so the
// stage first moves the group's bits into lane bits: every group bit that the
// stream carries in a time bit is exchanged with a lane bit by a transposition
// (transposition.h, delay 2^j for time bit j). The stage then runs W/P sites in
// place: site m reads the lanes whose group bits spell operand i, computes the
// K-level DIF network, and writes slot r back to the lane of operand r. Slot r
// gets the twiddle W_N^((x mod 2^(b0-K+1)) * 2^s * brev_K(r)), the twiddle that
// the K radix-2 stages defer to their end (He and Torkelson's radix-2^2
// decomposition, generalized to 2^K). So K = 1 is the radix-2 pipeline, and
// slot 0 of every site needs no multiplier.
//
// The layout (which index bit every lane bit and time bit carries) is tracked
// at compile time. A group bit in time moves into the highest lane that holds
// an already processed bit, else into the highest lane that holds a bit of a
// later group. Low index bits (below log2 W) always return to their natural
// lane, so after the last stage lane l carries index bits l and the beats are
// a fixed permutation of the high index bits (StreamRadixOrder, for
// bitrev_reorder). With K = 1 the moves are those of stream_pipeline.
//
// A call processes BATCH transforms back to back. Every unit is one loop at
// II=1, and units are connected by depth-8 streams.
#ifndef SWIZZLE_STREAM_RADIX_H_
#define SWIZZLE_STREAM_RADIX_H_

#include "butterfly.h"
#include "common.h"
#include "plan.h"
#include "transposition.h"

namespace swizzle {

namespace detail {

enum { kMaxIndexBits = 24, kMaxGroups = 24, kMaxGroupBits = 4 };

struct PlanArray {
  int count;
  int k[kMaxGroups];
};

template <int... KS>
constexpr PlanArray plan_array(KList<KS...>) {
  return PlanArray{static_cast<int>(sizeof...(KS)), {KS...}};
}

// Index bit carried by every lane bit and every time bit of the stream.
struct StreamLayout {
  int lane[kMaxIndexBits];
  int time[kMaxIndexBits];
};

struct StreamMove {
  int lane;   // lane bit
  int time;   // time bit (the transposition delay is 2^time beats)
};

struct StreamGroup {
  int first;                          // b0, the highest index bit of the group
  int k;                              // number of index bits (radix 2^k)
  int moves;
  StreamMove move[kMaxGroupBits];
  StreamLayout layout;                // after the moves
  int lane_of[kMaxGroupBits];         // lane bit of index bit b0 - t
};

struct StreamSchedule {
  int ok;                             // 0 if the plan cannot be scheduled
  int groups;
  StreamGroup group[kMaxGroups];
  StreamLayout final_layout;
};

constexpr int stream_time_of(const StreamLayout& l, int tbits, int bit) {
  int j = -1;
  for (int i = 0; i < tbits; i++)
    if (l.time[i] == bit) j = i;
  return j;
}

constexpr int stream_lane_of(const StreamLayout& l, int w, int bit) {
  int j = -1;
  for (int i = 0; i < w; i++)
    if (l.lane[i] == bit) j = i;
  return j;
}

constexpr StreamSchedule stream_schedule(int n, int w, PlanArray plan) {
  StreamSchedule s{};
  StreamLayout cur{};
  s.ok = 1;
  s.groups = plan.count;
  for (int k = 0; k < w; k++) cur.lane[k] = k;
  for (int j = 0; j < n - w; j++) cur.time[j] = w + j;
  int top = n - 1;                    // highest index bit not processed yet
  for (int g = 0; g < plan.count; g++) {
    const int K = plan.k[g];
    const int low = top - K + 1;
    if (K < 1 || K > w || K > kMaxGroupBits || low < 0) {
      s.ok = 0;
      return s;
    }
    s.group[g].first = top;
    s.group[g].k = K;
    s.group[g].moves = 0;
    // Low index bits of the group that the stream carries in time return to
    // their natural lane. That lane holds a processed high bit.
    for (int b = top; b >= low; b--) {
      if (b >= w || cur.lane[b] == b) continue;
      const int j = stream_time_of(cur, n - w, b);
      if (j < 0 || cur.lane[b] <= top) {
        s.ok = 0;
        return s;
      }
      s.group[g].move[s.group[g].moves++] = StreamMove{b, j};
      cur.time[j] = cur.lane[b];
      cur.lane[b] = b;
    }
    // High index bits of the group move into a lane that holds a processed
    // bit, else into one that holds a bit of a later group.
    for (int b = top; b >= low; b--) {
      if (b < w || stream_lane_of(cur, w, b) >= 0) continue;
      const int j = stream_time_of(cur, n - w, b);
      int lane = -1;
      for (int k = w - 1; k >= 0 && lane < 0; k--)
        if (cur.lane[k] > top) lane = k;
      for (int k = w - 1; k >= 0 && lane < 0; k--)
        if (cur.lane[k] < low) lane = k;
      if (j < 0 || lane < 0) {
        s.ok = 0;
        return s;
      }
      s.group[g].move[s.group[g].moves++] = StreamMove{lane, j};
      cur.time[j] = cur.lane[lane];
      cur.lane[lane] = b;
    }
    s.group[g].layout = cur;
    for (int t = 0; t < K; t++) s.group[g].lane_of[t] = stream_lane_of(cur, w, top - t);
    top = low - 1;
  }
  if (top != -1) s.ok = 0;
  for (int k = 0; k < w; k++)
    if (cur.lane[k] != k) s.ok = 0;
  s.final_layout = cur;
  return s;
}

// Lane of operand i of site m: the bits of m fill the lane bits outside the
// group, low to high, and the group bits spell i (b0 is its top bit).
constexpr int stream_operand_lane(const StreamGroup& g, int w, int site, int i) {
  int lane = 0, used = 0;
  for (int k = 0; k < w; k++) {
    bool in_group = false;
    for (int t = 0; t < g.k; t++)
      if (g.lane_of[t] == k) in_group = true;
    if (in_group) continue;
    lane |= ((site >> used) & 1) << k;
    used++;
  }
  for (int t = 0; t < g.k; t++) lane |= ((i >> (g.k - 1 - t)) & 1) << g.lane_of[t];
  return lane;
}

// Twiddle exponent of slot r of site m at beat cb, reduced mod N.
constexpr int stream_radix_exponent(const StreamGroup& g, int n, int w, int site, int cb, int r) {
  const int low = g.first - g.k + 1;
  const int lane = stream_operand_lane(g, w, site, 0);
  unsigned x = 0;                     // index bits below the group
  for (int k = 0; k < w; k++)
    if (g.layout.lane[k] < low) x |= static_cast<unsigned>((lane >> k) & 1) << g.layout.lane[k];
  for (int j = 0; j < n - w; j++)
    if (g.layout.time[j] < low) x |= static_cast<unsigned>((cb >> j) & 1) << g.layout.time[j];
  const int s = n - 1 - g.first;
  return static_cast<int>(((x << s) * bit_reverse(static_cast<unsigned>(r), g.k)) &
                          ((1u << n) - 1));
}

// Compile-time queries for template arguments.
template <int LOG2N, int LOG2W, typename KL>
struct StreamPlan {
  static constexpr StreamSchedule schedule() {
    return stream_schedule(LOG2N, LOG2W, plan_array(KL()));
  }
  static constexpr int ok() { return schedule().ok; }
  static constexpr int groups() { return schedule().groups; }
  static constexpr int k(int g) {
    const StreamSchedule s = schedule();
    return s.group[g].k;
  }
  static constexpr int first(int g) {
    const StreamSchedule s = schedule();
    return s.group[g].first;
  }
  static constexpr int moves(int g) {
    const StreamSchedule s = schedule();
    return s.group[g].moves;
  }
  static constexpr int move_lane(int g, int i) {
    const StreamSchedule s = schedule();
    return s.group[g].move[i].lane;
  }
  static constexpr int move_time(int g, int i) {
    const StreamSchedule s = schedule();
    return s.group[g].move[i].time;
  }
  static constexpr int operand_lane(int g, int site, int i) {
    const StreamSchedule s = schedule();
    return stream_operand_lane(s.group[g], LOG2W, site, i);
  }
  static constexpr int final_time(int j) {
    const StreamSchedule s = schedule();
    return s.final_layout.time[j];
  }
};

// Twiddles of slot SLOT of site SITE of group G for every beat of a transform.
// The kinds are those of RadixRom (butterfly.h). A ROM whose entries do not
// depend on the beat is read at a constant address.
template <int LOG2N, int LOG2W, typename KL, int G, int SITE, int SLOT>
struct StreamRadixRom {
  enum { R = 1 << (LOG2N - LOG2W), N = 1 << LOG2N, Q = N >= 4 ? N / 4 : 1 };
  float re[R];
  float im[R];
  unsigned char quad[R];
  int kind;
  bool constant;

  constexpr StreamRadixRom() : re{}, im{}, quad{}, kind(kRadixOne), constant(true) {
    const StreamSchedule s = StreamPlan<LOG2N, LOG2W, KL>::schedule();
    bool all_one = true, all_quarter = N >= 4;
    int e0 = 0;
    for (int c = 0; c < R; c++) {
      const int e = stream_radix_exponent(s.group[G], LOG2N, LOG2W, SITE, c, SLOT);
      const bool upper = 2 * e >= N;               // W^e = -W^(e - N/2)
      const int h = upper ? e - N / 2 : e;
      re[c] = static_cast<float>(upper ? -root_cos(h, LOG2N) : root_cos(h, LOG2N));
      im[c] = static_cast<float>(upper ? root_sin(h, LOG2N) : -root_sin(h, LOG2N));
      quad[c] = static_cast<unsigned char>((e / Q) & 3);
      if (c == 0) e0 = e;
      if (e != e0) constant = false;
      if (e != 0) all_one = false;
      if (e % Q != 0) all_quarter = false;
    }
    kind = all_one ? kRadixOne : (all_quarter ? kRadixQuarter : kRadixGeneral);
  }
};

template <int LOG2N, int LOG2W, typename KL, int G, int SITE, int SLOT>
inline cfloat stream_radix_twiddle(const cfloat& d, unsigned cb) {
#pragma HLS inline
  static constexpr StreamRadixRom<LOG2N, LOG2W, KL, G, SITE, SLOT> rom{};
  const unsigned c = rom.constant ? 0u : cb;
  cfloat r;
  if (rom.kind == kRadixOne) {
    r = d;
  } else if (rom.kind == kRadixQuarter) {          // multiply by (-j)^q
    const unsigned q = rom.quad[c];
    const float a = (q & 1u) ? d.im : d.re;
    const float b = (q & 1u) ? d.re : d.im;
    r.re = (q & 2u) ? -a : a;
    r.im = (q == 1u || q == 2u) ? -b : b;
  } else {
    const float wr = rom.re[c];
    const float wi = rom.im[c];
    r.re = fsub(fmul(d.re, wr), fmul(d.im, wi));
    r.im = fadd(fmul(d.re, wi), fmul(d.im, wr));
  }
  return r;
}

template <int LOG2N, int LOG2W, typename KL, int G, int SITE, int SLOT>
struct StreamRadixTwiddles {
  static void run(const cfloat* x, unsigned cb, cfloat* y) {
#pragma HLS inline
    y[SLOT] = stream_radix_twiddle<LOG2N, LOG2W, KL, G, SITE, SLOT>(x[SLOT], cb);
    StreamRadixTwiddles<LOG2N, LOG2W, KL, G, SITE, SLOT - 1>::run(x, cb, y);
  }
};

template <int LOG2N, int LOG2W, typename KL, int G, int SITE>
struct StreamRadixTwiddles<LOG2N, LOG2W, KL, G, SITE, 0> {
  static void run(const cfloat* x, unsigned, cfloat* y) {
#pragma HLS inline
    y[0] = x[0];
  }
};

// Arithmetic of one site: the K-level DIF network of the policy, then the
// deferred twiddles (none for the Hadamard transform).
template <typename BF>
struct StreamRadixArith;

template <>
struct StreamRadixArith<Fft> {
  template <int LOG2N, int LOG2W, typename KL, int G, int SITE, int K>
  static void site(cfloat x[1 << K], unsigned cb, cfloat y[1 << K]) {
#pragma HLS inline
    DifNetwork<FftOps, K, 0>::run(x);
    StreamRadixTwiddles<LOG2N, LOG2W, KL, G, SITE, (1 << K) - 1>::run(x, cb, y);
  }
};

template <>
struct StreamRadixArith<Hadamard> {
  template <int LOG2N, int LOG2W, typename KL, int G, int SITE, int K>
  static void site(float x[1 << K], unsigned, float y[1 << K]) {
#pragma HLS inline
    DifNetwork<HadamardOps, K, 0>::run(x);
    for (int i = 0; i < (1 << K); i++) {
#pragma HLS unroll
      y[i] = x[i];
    }
  }
};

// Operands I, I-1, ..., 0 of site SITE: a[I] = lane[operand_lane(I)].
template <int LOG2N, int LOG2W, typename KL, int G, int SITE, int I>
struct StreamGather {
  template <typename T>
  static void run(const T* lane, T* a) {
#pragma HLS inline
    enum { L = StreamPlan<LOG2N, LOG2W, KL>::operand_lane(G, SITE, I) };
    a[I] = lane[L];
    StreamGather<LOG2N, LOG2W, KL, G, SITE, I - 1>::run(lane, a);
  }
};

template <int LOG2N, int LOG2W, typename KL, int G, int SITE>
struct StreamGather<LOG2N, LOG2W, KL, G, SITE, -1> {
  template <typename T>
  static void run(const T*, T*) {}
};

// Slots I, I-1, ..., 0 return to the lanes of the operands with their index.
template <int LOG2N, int LOG2W, typename KL, int G, int SITE, int I>
struct StreamScatter {
  template <typename T>
  static void run(const T* z, T* lane) {
#pragma HLS inline
    enum { L = StreamPlan<LOG2N, LOG2W, KL>::operand_lane(G, SITE, I) };
    lane[L] = z[I];
    StreamScatter<LOG2N, LOG2W, KL, G, SITE, I - 1>::run(z, lane);
  }
};

template <int LOG2N, int LOG2W, typename KL, int G, int SITE>
struct StreamScatter<LOG2N, LOG2W, KL, G, SITE, -1> {
  template <typename T>
  static void run(const T*, T*) {}
};

// Sites M, M-1, ..., 0 of group G.
template <typename BF, int LOG2N, int LOG2W, typename KL, int G, int M>
struct StreamRadixSites {
  typedef typename BF::value_type T;
  enum { K = StreamPlan<LOG2N, LOG2W, KL>::k(G), P = 1 << K };
  static void run(const T* x, unsigned cb, T* y) {
#pragma HLS inline
    T a[P], z[P];
#pragma HLS array_partition variable=a type=complete
#pragma HLS array_partition variable=z type=complete
    StreamGather<LOG2N, LOG2W, KL, G, M, P - 1>::run(x, a);
    StreamRadixArith<BF>::template site<LOG2N, LOG2W, KL, G, M, K>(a, cb, z);
    StreamScatter<LOG2N, LOG2W, KL, G, M, P - 1>::run(z, y);
    StreamRadixSites<BF, LOG2N, LOG2W, KL, G, M - 1>::run(x, cb, y);
  }
};

template <typename BF, int LOG2N, int LOG2W, typename KL, int G>
struct StreamRadixSites<BF, LOG2N, LOG2W, KL, G, -1> {
  typedef typename BF::value_type T;
  static void run(const T*, unsigned, T*) {}
};

}  // namespace detail

// The butterflies of group G of the plan, after its transpositions.
template <typename BF, int LOG2N, int LOG2W, typename KL, int G, int BATCH>
void stream_radix_stage(hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& in,
                        hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& out) {
  typedef typename BF::value_type T;
  typedef detail::StreamPlan<LOG2N, LOG2W, KL> Plan;
  enum : unsigned {
    W = 1u << LOG2W,
    R = 1u << (LOG2N - LOG2W),
    BEATS = BATCH * R,
    SITES = W >> Plan::k(G)
  };
  for (unsigned t = 0; t < BEATS; t++) {
    SWIZZLE_PIPELINE
    const Beat<T, W> x = in.read();
    Beat<T, W> y;
    detail::StreamRadixSites<BF, LOG2N, LOG2W, KL, G, SITES - 1>::run(x.lane, t & (R - 1), y.lane);
    out.write(y);
  }
}

namespace detail {

// Transposition I of group G, then the remaining ones and the stage.
template <typename BF, int LOG2N, int LOG2W, typename KL, int BATCH, int G, int I,
          bool STAGE = (I == StreamPlan<LOG2N, LOG2W, KL>::moves(G))>
struct StreamRadixUnit {
  typedef typename BF::value_type T;
  typedef hls::stream<Beat<T, 1 << LOG2W> > Stream;
  typedef StreamPlan<LOG2N, LOG2W, KL> Plan;
  enum : unsigned { BEATS = BATCH * (1u << (LOG2N - LOG2W)) };
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    Stream mid;
#pragma HLS stream variable=mid depth=8
    transposition<T, LOG2W, Plan::move_time(G, I), BEATS, Plan::move_lane(G, I)>(in, mid);
    StreamRadixUnit<BF, LOG2N, LOG2W, KL, BATCH, G, I + 1>::run(mid, out);
  }
};

template <typename BF, int LOG2N, int LOG2W, typename KL, int BATCH, int G, int I>
struct StreamRadixUnit<BF, LOG2N, LOG2W, KL, BATCH, G, I, true> {
  typedef hls::stream<Beat<typename BF::value_type, 1 << LOG2W> > Stream;
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    stream_radix_stage<BF, LOG2N, LOG2W, KL, G, BATCH>(in, out);
  }
};

template <typename BF, int LOG2N, int LOG2W, typename KL, int BATCH, int G,
          bool LAST = (G + 1 == StreamPlan<LOG2N, LOG2W, KL>::groups())>
struct StreamRadixChain {
  typedef hls::stream<Beat<typename BF::value_type, 1 << LOG2W> > Stream;
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    Stream mid;
#pragma HLS stream variable=mid depth=8
    StreamRadixUnit<BF, LOG2N, LOG2W, KL, BATCH, G, 0>::run(in, mid);
    StreamRadixChain<BF, LOG2N, LOG2W, KL, BATCH, G + 1>::run(mid, out);
  }
};

template <typename BF, int LOG2N, int LOG2W, typename KL, int BATCH, int G>
struct StreamRadixChain<BF, LOG2N, LOG2W, KL, BATCH, G, true> {
  typedef hls::stream<Beat<typename BF::value_type, 1 << LOG2W> > Stream;
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    StreamRadixUnit<BF, LOG2N, LOG2W, KL, BATCH, G, 0>::run(in, out);
  }
};

template <int LOG2N, int LOG2W, typename KL, int J>
struct StreamOrderBits {
  static unsigned run(unsigned tau) {
#pragma HLS inline
    enum { TO = StreamPlan<LOG2N, LOG2W, KL>::final_time(J) - LOG2W };
    return (((tau >> J) & 1u) << TO) | StreamOrderBits<LOG2N, LOG2W, KL, J - 1>::run(tau);
  }
};

template <int LOG2N, int LOG2W, typename KL>
struct StreamOrderBits<LOG2N, LOG2W, KL, -1> {
  static unsigned run(unsigned) { return 0; }
};

}  // namespace detail

// Output order of stream_radix_pipeline for bitrev_reorder (reorder.h): beat
// tau of a transform holds the natural-order beat at(tau), whose bits are a
// fixed permutation of the bits of tau.
template <int LOG2N, int LOG2W, typename PLAN>
struct StreamRadixOrder {
  typedef typename detail::PlanOf<PLAN, LOG2N>::type Ks;
  template <int BITS>
  static unsigned at(unsigned tau) {
#pragma HLS inline
    static_assert(BITS == LOG2N - LOG2W, "the order permutes the beats of one transform");
    return detail::StreamOrderBits<LOG2N, LOG2W, Ks, BITS - 1>::run(tau);
  }
};

// Streaming pipeline with a plan of radices: Radix<4>, Radix<8>, or
// Stages<8, 8, 4, 4> (first stage first). Every radix must be at most W, and
// the radices must multiply to N. Radix<2> builds the moves and butterflies of
// stream_pipeline. Call from a function with #pragma HLS dataflow, and follow
// it with bitrev_reorder<..., StreamRadixOrder<LOG2N, LOG2W, PLAN>, ...> for
// natural-order FFT results.
template <typename BF, int LOG2N, int LOG2W, int BATCH, typename PLAN>
void stream_radix_pipeline(hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& in,
                           hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& out) {
#pragma HLS inline
  typedef typename detail::PlanOf<PLAN, LOG2N>::type Ks;
  static_assert(LOG2W >= 1 && LOG2W < LOG2N, "need 2 <= W < N");
  static_assert(detail::PlanValid<PLAN>::value, "every radix must be a power of two");
  static_assert(detail::KSum<Ks>::value == LOG2N, "the radices of the plan must multiply to N");
  static_assert(detail::StreamPlan<LOG2N, LOG2W, Ks>::ok(),
                "every radix must be at most W (and at most 16)");
  detail::StreamRadixChain<BF, LOG2N, LOG2W, Ks, BATCH, 0>::run(in, out);
}

}  // namespace swizzle

#endif
