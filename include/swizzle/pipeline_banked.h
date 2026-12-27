// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Constant-geometry pipeline built from banked XOR-swizzled stage buffers.
//
// Every stage stores its input in a StageBuffer with stride N/2, reads the
// operand pairs (j, j + N/2) of W/2 butterflies per cycle, and emits the
// results of butterfly j at positions 2j and 2j+1. The output of each stage is
// therefore a natural-order stream again, and all stages share one structure.
//
// With the Fft policy the pipeline computes a decimation-in-frequency FFT whose
// results leave in bit-reversed order (follow it with bitrev_reorder for
// natural order). With the Hadamard policy the results are in natural order.
//
// A call processes BATCH transforms back to back: each stage is one loop at
// II=1 over all beats, and consecutive stages are connected by depth-8 streams.
#ifndef SWIZZLE_PIPELINE_BANKED_H_
#define SWIZZLE_PIPELINE_BANKED_H_

#include "common.h"
#include "plan.h"
#include "radix_buffer.h"
#include "stage_buffer.h"

namespace swizzle {

namespace detail {

// Butterfly sites M, M-1, ..., 0 of one constant-geometry stage.
template <typename BF, int LOG2N, int LOG2W, int STAGE, int M>
struct BankedSites {
  typedef typename BF::value_type T;
  static void run(const T* lo, const T* hi, unsigned cb, T* y) {
#pragma HLS inline
    BF::template banked<LOG2N, LOG2W, STAGE, M>(lo[M], hi[M], cb, y[2 * M], y[2 * M + 1]);
    BankedSites<BF, LOG2N, LOG2W, STAGE, M - 1>::run(lo, hi, cb, y);
  }
};

template <typename BF, int LOG2N, int LOG2W, int STAGE>
struct BankedSites<BF, LOG2N, LOG2W, STAGE, -1> {
  typedef typename BF::value_type T;
  static void run(const T*, const T*, unsigned, T*) {}
};

}  // namespace detail

// BUF is the stage buffer: StageBuffer, or any template with the same interface
// (W, H, LAG, write, read).
template <typename BF, int LOG2N, int LOG2W, int STAGE, int BATCH,
          template <typename, int, int> class BUF = StageBuffer>
void banked_stage(hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& in,
                  hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& out) {
  typedef typename BF::value_type T;
  typedef BUF<T, LOG2W, LOG2N - 1> Buf;
  enum : unsigned { W = Buf::W, H = Buf::H, R = 1u << (LOG2N - LOG2W), BEATS = BATCH * R };

  Buf buf;

  for (unsigned t = 0; t < BEATS + Buf::LAG; t++) {
    SWIZZLE_PIPELINE
    Beat<T, W> y;
    if (t >= Buf::LAG) {
      const unsigned c = t - Buf::LAG;
      T lo[H], hi[H];
      buf.read(c, lo, hi);
      detail::BankedSites<BF, LOG2N, LOG2W, STAGE, H - 1>::run(lo, hi, c & (R - 1), y.lane);
    }
    if (t < BEATS) {
      const Beat<T, W> x = in.read();
      buf.write(t, x.lane);
    }
    if (t >= Buf::LAG) out.write(y);
  }
}

namespace detail {

// Stages LOG2N-REMAINING .. LOG2N-1, connected by depth-8 streams.
template <typename BF, int LOG2N, int LOG2W, int BATCH, int REMAINING,
          template <typename, int, int> class BUF = StageBuffer>
struct BankedChain {
  typedef hls::stream<Beat<typename BF::value_type, 1 << LOG2W> > Stream;
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    Stream mid;
#pragma HLS stream variable=mid depth=8
    banked_stage<BF, LOG2N, LOG2W, LOG2N - REMAINING, BATCH, BUF>(in, mid);
    BankedChain<BF, LOG2N, LOG2W, BATCH, REMAINING - 1, BUF>::run(mid, out);
  }
};

template <typename BF, int LOG2N, int LOG2W, int BATCH, template <typename, int, int> class BUF>
struct BankedChain<BF, LOG2N, LOG2W, BATCH, 1, BUF> {
  typedef hls::stream<Beat<typename BF::value_type, 1 << LOG2W> > Stream;
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    banked_stage<BF, LOG2N, LOG2W, LOG2N - 1, BATCH, BUF>(in, out);
  }
};

}  // namespace detail

// Call from a function with #pragma HLS dataflow.
template <typename BF, int LOG2N, int LOG2W, int BATCH>
void banked_pipeline(hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& in,
                     hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& out) {
#pragma HLS inline
  static_assert(LOG2W >= 1 && LOG2W < LOG2N, "need 2 <= W < N");
  detail::BankedChain<BF, LOG2N, LOG2W, BATCH, LOG2N>::run(in, out);
}

// The same pipeline with another stage buffer (see BUF above).
template <template <typename, int, int> class BUF, typename BF, int LOG2N, int LOG2W, int BATCH>
void banked_pipeline_with(hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& in,
                          hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& out) {
#pragma HLS inline
  static_assert(LOG2W >= 1 && LOG2W < LOG2N, "need 2 <= W < N");
  detail::BankedChain<BF, LOG2N, LOG2W, BATCH, LOG2N, BUF>::run(in, out);
}

// ------------------------------------------------------------ higher radices
//
// A radix-2^K stage replaces K radix-2 stages. It stores its input in a
// RadixBuffer, reads the P = 2^K operands (u, u + N/P, ..., u + (P-1)N/P) of
// W/P butterflies per cycle, and emits the results of butterfly u at
// positions P*u .. P*u + P-1, so its output is a natural-order stream again.
// The policy provides the site: BF::site<K, LOG2N, LOG2W, STAGE, M>(in, cb, out)
// (see butterfly.h). The results are those of the radix-2 pipeline, in the same
// order.

template <typename BF, int LOG2N, int LOG2W, int K, int STAGE, int BATCH>
void radix_stage(hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& in,
                 hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& out);

namespace detail {

// One stage of radix 2^K starting at radix-2 stage STAGE. Radix 2 uses the
// radix-2 stage of the pipeline above.
template <typename BF, int LOG2N, int LOG2W, int K, int STAGE, int BATCH>
struct PlanStage {
  typedef hls::stream<Beat<typename BF::value_type, 1 << LOG2W> > Stream;
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    radix_stage<BF, LOG2N, LOG2W, K, STAGE, BATCH>(in, out);
  }
};

template <typename BF, int LOG2N, int LOG2W, int STAGE, int BATCH>
struct PlanStage<BF, LOG2N, LOG2W, 1, STAGE, BATCH> {
  typedef hls::stream<Beat<typename BF::value_type, 1 << LOG2W> > Stream;
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    banked_stage<BF, LOG2N, LOG2W, STAGE, BATCH>(in, out);
  }
};

template <typename BF, int LOG2N, int LOG2W, int BATCH, int STAGE, typename KL>
struct PlanChain;

template <typename BF, int LOG2N, int LOG2W, int BATCH, int STAGE, int K>
struct PlanChain<BF, LOG2N, LOG2W, BATCH, STAGE, KList<K> > {
  typedef hls::stream<Beat<typename BF::value_type, 1 << LOG2W> > Stream;
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    PlanStage<BF, LOG2N, LOG2W, K, STAGE, BATCH>::run(in, out);
  }
};

template <typename BF, int LOG2N, int LOG2W, int BATCH, int STAGE, int K, int K2, int... KS>
struct PlanChain<BF, LOG2N, LOG2W, BATCH, STAGE, KList<K, K2, KS...> > {
  typedef hls::stream<Beat<typename BF::value_type, 1 << LOG2W> > Stream;
  static void run(Stream& in, Stream& out) {
#pragma HLS inline
    Stream mid;
#pragma HLS stream variable=mid depth=8
    PlanStage<BF, LOG2N, LOG2W, K, STAGE, BATCH>::run(in, mid);
    PlanChain<BF, LOG2N, LOG2W, BATCH, STAGE + K, KList<K2, KS...> >::run(mid, out);
  }
};

// Sites M, M-1, ..., 0 of one radix-2^K stage.
template <typename BF, int LOG2N, int LOG2W, int K, int STAGE, int M>
struct RadixSites {
  typedef typename BF::value_type T;
  enum { P = 1 << K, SITES = (1 << LOG2W) / P };
  static void run(T op[P][SITES], unsigned cb, T* y) {
#pragma HLS inline
    T x[P], z[P];
#pragma HLS array_partition variable=x type=complete
#pragma HLS array_partition variable=z type=complete
    for (int i = 0; i < P; i++) {
#pragma HLS unroll
      x[i] = op[i][M];
    }
    BF::template site<K, LOG2N, LOG2W, STAGE, M>(x, cb, z);
    for (int r = 0; r < P; r++) {
#pragma HLS unroll
      y[P * M + r] = z[r];
    }
    RadixSites<BF, LOG2N, LOG2W, K, STAGE, M - 1>::run(op, cb, y);
  }
};

template <typename BF, int LOG2N, int LOG2W, int K, int STAGE>
struct RadixSites<BF, LOG2N, LOG2W, K, STAGE, -1> {
  typedef typename BF::value_type T;
  enum { P = 1 << K, SITES = (1 << LOG2W) / P };
  static void run(T[P][SITES], unsigned, T*) {}
};

}  // namespace detail

template <typename BF, int LOG2N, int LOG2W, int K, int STAGE, int BATCH>
void radix_stage(hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& in,
                 hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& out) {
  typedef typename BF::value_type T;
  typedef RadixBuffer<T, LOG2W, LOG2N, K> Buf;
  enum : unsigned { W = Buf::W, P = Buf::P, M = Buf::M, R = Buf::R, BEATS = BATCH * R };

  Buf buf;

  for (unsigned t = 0; t < BEATS + Buf::LAG; t++) {
    SWIZZLE_PIPELINE
    Beat<T, W> y;
    if (t >= Buf::LAG) {
      const unsigned c = t - Buf::LAG;
      T op[P][M];
#pragma HLS array_partition variable=op type=complete dim=0
      buf.read(c, op);
      detail::RadixSites<BF, LOG2N, LOG2W, K, STAGE, M - 1>::run(op, c & (R - 1), y.lane);
    }
    if (t < BEATS) {
      const Beat<T, W> x = in.read();
      buf.write(t, x.lane);
    }
    if (t >= Buf::LAG) out.write(y);
  }
}

// Pipeline with a plan of radices: Radix<4>, Radix<8>, or Stages<8, 8, 4, 4>
// (first stage first; the radices must multiply to N, and every stage needs
// radix <= W and N/radix >= W). Radix<2> builds the same stages as the
// overload above. Call from a function with #pragma HLS dataflow.
template <typename BF, int LOG2N, int LOG2W, int BATCH, typename PLAN>
void banked_pipeline(hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& in,
                     hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >& out) {
#pragma HLS inline
  typedef typename detail::PlanOf<PLAN, LOG2N>::type Ks;
  static_assert(LOG2W >= 1 && LOG2W < LOG2N, "need 2 <= W < N");
  static_assert(detail::PlanValid<PLAN>::value, "every radix must be a power of two");
  static_assert(detail::KSum<Ks>::value == LOG2N, "the radices of the plan must multiply to N");
  detail::PlanChain<BF, LOG2N, LOG2W, BATCH, 0, Ks>::run(in, out);
}

}  // namespace swizzle

#endif
