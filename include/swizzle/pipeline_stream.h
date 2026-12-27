// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Streaming pipeline built from transpositions (delay-switch-delay elements).
//
// Lane l of beat t carries element t*W + l. Before each stage whose stride is
// at least W, a transposition moves the stride bit into the top lane bit, so
// W/2 butterfly sites read the fixed lane pairs (m, m + W/2). One more
// transposition restores the lane order, and the remaining log2(W) stages pair
// lanes of one beat through fixed wiring.
//
// Output order: lanes are in natural order, and the beat at position tau of a
// transform holds the elements whose index without the lane bits is tau rotated
// left by one (StreamOrder in reorder.h). With the Fft policy the element at
// index x holds the result with the bit-reversed index, so lane l carries a
// contiguous block of N/W results.
//
// A call processes BATCH transforms back to back. Every unit is one loop at
// II=1, and units are connected by depth-8 streams.
#ifndef SWIZZLE_PIPELINE_STREAM_H_
#define SWIZZLE_PIPELINE_STREAM_H_

#include "common.h"
#include "transposition.h"

namespace swizzle {

namespace detail {

template <typename BF, int LOG2N, int LOG2W, int STAGE, int M>
struct StreamSites {
  typedef typename BF::value_type T;
  enum { H = 1 << (LOG2W - 1) };
  static void run(const T* x, unsigned cb, T* y) {
#pragma HLS inline
    BF::template stream<LOG2N, LOG2W, STAGE, M>(x[M], x[M + H], cb, y[M], y[M + H]);
    StreamSites<BF, LOG2N, LOG2W, STAGE, M - 1>::run(x, cb, y);
  }
};

template <typename BF, int LOG2N, int LOG2W, int STAGE>
struct StreamSites<BF, LOG2N, LOG2W, STAGE, -1> {
  typedef typename BF::value_type T;
  static void run(const T*, unsigned, T*) {}
};

// Site I of a tail stage pairs lane L (bit log2(D) clear) with lane L + D.
template <typename BF, int LOG2N, int LOG2W, int STAGE, int I>
struct TailSites {
  typedef typename BF::value_type T;
  enum {
    LOG2D = LOG2N - 1 - STAGE,
    D = 1 << LOG2D,
    L = ((I >> LOG2D) << (LOG2D + 1)) | (I & (D - 1))
  };
  static void run(const T* x, unsigned cb, T* y) {
#pragma HLS inline
    BF::template tail<LOG2N, LOG2W, STAGE, L>(x[L], x[L + D], cb, y[L], y[L + D]);
    TailSites<BF, LOG2N, LOG2W, STAGE, I - 1>::run(x, cb, y);
  }
};

template <typename BF, int LOG2N, int LOG2W, int STAGE>
struct TailSites<BF, LOG2N, LOG2W, STAGE, -1> {
  typedef typename BF::value_type T;
  static void run(const T*, unsigned, T*) {}
};

}  // namespace detail

// Butterflies of a stage with stride >= W, after its transposition.
template <typename BF, int LOG2N, int LOG2W, int STAGE, int BATCH>
void stream_stage(hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& in,
                  hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& out) {
  typedef typename BF::value_type T;
  enum : unsigned { W = 1u << LOG2W, H = W / 2, R = 1u << (LOG2N - LOG2W), BEATS = BATCH * R };
  for (unsigned t = 0; t < BEATS; t++) {
    SWIZZLE_PIPELINE
    const Beat<T, W> x = in.read();
    Beat<T, W> y;
    detail::StreamSites<BF, LOG2N, LOG2W, STAGE, H - 1>::run(x.lane, t & (R - 1), y.lane);
    out.write(y);
  }
}

// Butterflies of a stage with stride < W: lanes of one beat, fixed wiring.
template <typename BF, int LOG2N, int LOG2W, int STAGE, int BATCH>
void tail_stage(hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& in,
                hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& out) {
  typedef typename BF::value_type T;
  enum : unsigned { W = 1u << LOG2W, H = W / 2, R = 1u << (LOG2N - LOG2W), BEATS = BATCH * R };
  for (unsigned t = 0; t < BEATS; t++) {
    SWIZZLE_PIPELINE
    const Beat<T, W> x = in.read();
    Beat<T, W> y;
    detail::TailSites<BF, LOG2N, LOG2W, STAGE, H - 1>::run(x.lane, t & (R - 1), y.lane);
    out.write(y);
  }
}

namespace detail {

enum StageKind { kTransposed = 0, kRestore = 1, kTail = 2 };

constexpr int stage_kind(int log2n, int log2w, int stage) {
  return stage < log2n - log2w ? kTransposed : (stage == log2n - log2w ? kRestore : kTail);
}

template <typename BF, int LOG2N, int LOG2W, int BATCH, int STAGE,
          int KIND = stage_kind(LOG2N, LOG2W, STAGE)>
struct StreamUnit;

// Stride >= W: transposition with delay R / 2^(STAGE+1), then the butterflies.
template <typename BF, int LOG2N, int LOG2W, int BATCH, int STAGE>
struct StreamUnit<BF, LOG2N, LOG2W, BATCH, STAGE, kTransposed> {
  typedef typename BF::value_type T;
  typedef hls::stream<Beat<T, 1 << LOG2W> > Stream;
  enum : unsigned { BEATS = BATCH * (1u << (LOG2N - LOG2W)) };
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    Stream mid;
#pragma HLS stream variable=mid depth=8
    transposition<T, LOG2W, LOG2N - LOG2W - 1 - STAGE, BEATS>(in, mid);
    stream_stage<BF, LOG2N, LOG2W, STAGE, BATCH>(mid, out);
  }
};

// First stage with stride < W: restore the lane order, then pair lanes.
template <typename BF, int LOG2N, int LOG2W, int BATCH, int STAGE>
struct StreamUnit<BF, LOG2N, LOG2W, BATCH, STAGE, kRestore> {
  typedef typename BF::value_type T;
  typedef hls::stream<Beat<T, 1 << LOG2W> > Stream;
  enum : unsigned { BEATS = BATCH * (1u << (LOG2N - LOG2W)) };
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    Stream mid;
#pragma HLS stream variable=mid depth=8
    transposition<T, LOG2W, LOG2N - LOG2W - 1, BEATS>(in, mid);
    tail_stage<BF, LOG2N, LOG2W, STAGE, BATCH>(mid, out);
  }
};

template <typename BF, int LOG2N, int LOG2W, int BATCH, int STAGE>
struct StreamUnit<BF, LOG2N, LOG2W, BATCH, STAGE, kTail> {
  typedef hls::stream<Beat<typename BF::value_type, 1 << LOG2W> > Stream;
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    tail_stage<BF, LOG2N, LOG2W, STAGE, BATCH>(in, out);
  }
};

template <typename BF, int LOG2N, int LOG2W, int BATCH, int REMAINING>
struct StreamChain {
  typedef hls::stream<Beat<typename BF::value_type, 1 << LOG2W> > Stream;
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    Stream mid;
#pragma HLS stream variable=mid depth=8
    StreamUnit<BF, LOG2N, LOG2W, BATCH, LOG2N - REMAINING>::run(in, mid);
    StreamChain<BF, LOG2N, LOG2W, BATCH, REMAINING - 1>::run(mid, out);
  }
};

template <typename BF, int LOG2N, int LOG2W, int BATCH>
struct StreamChain<BF, LOG2N, LOG2W, BATCH, 1> {
  typedef hls::stream<Beat<typename BF::value_type, 1 << LOG2W> > Stream;
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    StreamUnit<BF, LOG2N, LOG2W, BATCH, LOG2N - 1>::run(in, out);
  }
};

}  // namespace detail

// Call from a function with #pragma HLS dataflow.
template <typename BF, int LOG2N, int LOG2W, int BATCH>
void stream_pipeline(hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& in,
                     hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& out) {
#pragma HLS inline
  static_assert(LOG2W >= 1 && LOG2W < LOG2N, "need 2 <= W < N");
  detail::StreamChain<BF, LOG2N, LOG2W, BATCH, LOG2N>::run(in, out);
}

}  // namespace swizzle

#endif
