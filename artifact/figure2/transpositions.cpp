// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Figure 2 and Proposition 1.
//
// (b) Streams the element indices 0..N-1 through the transpositions that
//     streaming_pipeline instantiates and prints the delay of each one and the
//     butterfly stride on its output lanes.
// (c) Checks that one delay-switch-delay element of delay d = 2^h exchanges the
//     top lane bit with time bit h, for all sizes up to N = 1024 and W = 64.
#include <cstdio>
#include <vector>

#include "swizzle/transposition.h"

using swizzle::Beat;

template <int LOG2N, int LOG2W>
using Stream = hls::stream<Beat<unsigned, 1 << LOG2W> >;

template <int LOG2N, int LOG2W>
static void natural(hls::stream<Beat<unsigned, 1 << LOG2W> >& s) {
  for (unsigned t = 0; t < (1u << (LOG2N - LOG2W)); t++) {
    Beat<unsigned, 1 << LOG2W> x;
    for (unsigned l = 0; l < (1u << LOG2W); l++) x.lane[l] = (t << LOG2W) + l;
    s.write(x);
  }
}

// ----------------------------------------------------- (c) one element, all sizes

static int checks = 0, failures = 0;

template <int LOG2N, int LOG2W, int H>
struct Element {
  static void run() {
    enum : unsigned { W = 1u << LOG2W, BEATS = 1u << (LOG2N - LOG2W) };
    hls::stream<Beat<unsigned, W> > in, out;
    natural<LOG2N, LOG2W>(in);
    swizzle::transposition<unsigned, LOG2W, H, BEATS>(in, out);
    bool ok = true;
    for (unsigned t = 0; t < BEATS; t++) {
      const Beat<unsigned, W> y = out.read();
      for (unsigned l = 0; l < W; l++) {
        const unsigned lane_bit = l >> (LOG2W - 1), time_bit = (t >> H) & 1u;
        // Beat t, lane l must carry the element that entered at the position
        // with these two bits exchanged.
        const unsigned lane = (l & (W / 2 - 1)) | (time_bit << (LOG2W - 1));
        const unsigned beat = (t & ~(1u << H)) | (lane_bit << H);
        ok = ok && y.lane[l] == beat * W + lane;
      }
    }
    checks++;
    if (!ok) failures++;
    Element<LOG2N, LOG2W, H - 1>::run();
  }
};
template <int LOG2N, int LOG2W>
struct Element<LOG2N, LOG2W, -1> { static void run() {} };

template <int LOG2N, int LOG2W>
struct Widths {
  static void run() {
    Element<LOG2N, LOG2W, LOG2N - LOG2W - 1>::run();
    Widths<LOG2N, LOG2W - 1>::run();
  }
};
template <int LOG2N>
struct Widths<LOG2N, 0> { static void run() {} };

// ----------------------------------------------------------- (b) the pipeline

// Stage S (stride N/2^(S+1)) needs partners N/2^(S+1) apart on one beat. The
// transposition in front of it has a delay of N/(2W*2^S) beats.
template <int LOG2N, int LOG2W, int S, bool MORE = (LOG2N - LOG2W - 1 - S >= 0)>
struct Chain {
  static unsigned run(hls::stream<Beat<unsigned, 1 << LOG2W> >& in) {
    enum : unsigned { W = 1u << LOG2W, BEATS = 1u << (LOG2N - LOG2W) };
    hls::stream<Beat<unsigned, W> > out, next;
    swizzle::transposition<unsigned, LOG2W, LOG2N - LOG2W - 1 - S, BEATS>(in, out);
    const unsigned stride = 1u << (LOG2N - 1 - S), delay = 1u << (LOG2N - LOG2W - 1 - S);
    bool ok = true;
    for (unsigned t = 0; t < BEATS; t++) {
      const Beat<unsigned, W> y = out.read();
      for (unsigned m = 0; m < W / 2; m++) ok = ok && y.lane[m + W / 2] - y.lane[m] == stride;
      next.write(y);
    }
    std::printf("  T%d: delay %3u beats, stores %4u samples, lanes (l, l + W/2) hold butterflies of stride %u%s\n",
                S, delay, W * delay, stride, ok ? "" : "  WRONG");
    checks++;
    if (!ok) failures++;
    return W * delay + Chain<LOG2N, LOG2W, S + 1>::run(next);
  }
};
template <int LOG2N, int LOG2W, int S>
struct Chain<LOG2N, LOG2W, S, false> {
  static unsigned run(hls::stream<Beat<unsigned, 1 << LOG2W> >& in) {
    // The restoring transposition before the within-beat stages.
    enum : unsigned { W = 1u << LOG2W, N = 1u << LOG2N, BEATS = N / W };
    hls::stream<Beat<unsigned, W> > out;
    swizzle::transposition<unsigned, LOG2W, LOG2N - LOG2W - 1, BEATS>(in, out);
    bool ok = true;
    for (unsigned t = 0; t < BEATS; t++) {
      const Beat<unsigned, W> y = out.read();
      for (unsigned l = 1; l < W; l++) ok = ok && (y.lane[l] ^ y.lane[0]) == l;
    }
    std::printf("  restore: delay %u beats, stores %u samples, each beat holds %u consecutive samples%s\n",
                N / (2 * W), N / 2, W, ok ? "" : "  WRONG");
    checks++;
    if (!ok) failures++;
    return N / 2;
  }
};

template <int LOG2N, int LOG2W>
static void pipeline() {
  enum : unsigned { N = 1u << LOG2N, W = 1u << LOG2W };
  std::printf("(b) N = %u, W = %u:\n", N, W);
  hls::stream<Beat<unsigned, W> > in;
  natural<LOG2N, LOG2W>(in);
  const unsigned total = Chain<LOG2N, LOG2W, 0>::run(in), expected = 3 * N / 2 - W;
  std::printf("  delay storage %u samples, 1.5N - W = %u\n", total, expected);
  checks++;
  if (total != expected) failures++;
}

int main() {
  pipeline<4, 2>();
  pipeline<10, 5>();
  Widths<2, 1>::run();
  Widths<4, 3>::run();
  Widths<6, 5>::run();
  Widths<8, 6>::run();
  Widths<10, 6>::run();
  std::printf("(c) Proposition 1 and the pipelines above: %d checks, %s\n", checks, failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
