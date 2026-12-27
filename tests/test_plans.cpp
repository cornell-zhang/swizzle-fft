// Copyright SwizzleFFT authors.
// SPDX-License-Identifier: MIT

// Radix plans that the kernels do not expose: mixed radices, and the streaming
// Hadamard transform with radix 4 and 8. The radix-2 pipelines, which the kernel
// checks compare with a reference model, are the reference here.
#include <cmath>
#include <cstdio>

#include "swizzle/butterfly.h"
#include "swizzle/ntt.h"
#include "swizzle/pipeline_banked.h"
#include "swizzle/pipeline_stream.h"
#include "swizzle/reorder.h"
#include "swizzle/stream_radix.h"

using namespace swizzle;

#ifdef EXPECT_REJECTED
// k = 385 > 2^8: the modular reduction would leave its range.
void rejected(ap_uint<17> a, ap_uint<17>& p, ap_uint<17>& q) {
  Ntt<98561>::butterfly(a, a, a, p, q);
}
#endif

enum { BATCH = 3 };

template <typename BF, int LOG2N, int LOG2W>
using Stream = hls::stream<Beat<typename BF::value_type, 1 << LOG2W> >;

// Natural-order output for both transforms and both pipelines.
template <typename BF, int LOG2N, int LOG2W, typename ORDER>
struct Natural {
  typedef Stream<BF, LOG2N, LOG2W> S;
  enum : unsigned { BEATS = BATCH << (LOG2N - LOG2W) };
  static void stream(S& in, S& out) { beat_reorder<float, LOG2N, LOG2W, ORDER, BEATS>(in, out); }
  static void banked(S& in, S& out) {
    while (!in.empty()) out.write(in.read());
  }
};
template <int LOG2N, int LOG2W, typename ORDER>
struct Natural<Fft, LOG2N, LOG2W, ORDER> {
  typedef Stream<Fft, LOG2N, LOG2W> S;
  enum : unsigned { BEATS = BATCH << (LOG2N - LOG2W) };
  static void stream(S& in, S& out) { bitrev_reorder<cfloat, LOG2N, LOG2W, ORDER, BEATS>(in, out); }
  static void banked(S& in, S& out) {
    bitrev_reorder<cfloat, LOG2N, LOG2W, IdentityOrder, BEATS>(in, out);
  }
};

static unsigned state = 1;
static float draw() {
  state = state * 1664525u + 1013904223u;
  return float(int(state >> 8) % 2001 - 1000) / 1000;
}
static void fill(float& x) { x = draw(); }
static void fill(cfloat& x) { x.re = draw(), x.im = draw(); }
static double distance(float a, float b) { return std::fabs(a - b); }
static double distance(cfloat a, cfloat b) { return std::hypot(a.re - b.re, a.im - b.im); }

template <typename BF, int LOG2N, int LOG2W, typename PLAN>
int check(const char* name) {
  typedef Stream<BF, LOG2N, LOG2W> S;
  S in[3], raw[3], out[3];
  for (int t = 0; t < BATCH << (LOG2N - LOG2W); t++) {
    Beat<typename BF::value_type, 1 << LOG2W> x;
    for (auto& v : x.lane) fill(v);
    for (S& s : in) s.write(x);
  }
  stream_pipeline<BF, LOG2N, LOG2W, BATCH>(in[0], raw[0]);
  Natural<BF, LOG2N, LOG2W, StreamOrder>::stream(raw[0], out[0]);
  stream_radix_pipeline<BF, LOG2N, LOG2W, BATCH, PLAN>(in[1], raw[1]);
  Natural<BF, LOG2N, LOG2W, StreamRadixOrder<LOG2N, LOG2W, PLAN> >::stream(raw[1], out[1]);
  banked_pipeline<BF, LOG2N, LOG2W, BATCH, PLAN>(in[2], raw[2]);
  Natural<BF, LOG2N, LOG2W, IdentityOrder>::banked(raw[2], out[2]);
  double worst = 0;
  int beats = 0;
  for (; !out[0].empty() && !out[1].empty() && !out[2].empty(); beats++) {
    const auto r = out[0].read(), s = out[1].read(), b = out[2].read();
    for (int l = 0; l < 1 << LOG2W; l++) {
      worst = std::fmax(worst, std::fmax(distance(r.lane[l], s.lane[l]), distance(r.lane[l], b.lane[l])));
    }
  }
  const bool pass = beats == BATCH << (LOG2N - LOG2W) && out[0].empty() && out[1].empty() &&
                    out[2].empty() && worst < 1e-3;
  std::printf("plans: %-32s largest difference %.1e, %s\n", name, worst, pass ? "PASS" : "FAIL");
  return pass ? 0 : 1;
}

int main() {
  int failed = 0;
  failed += check<Fft, 10, 4, Stages<8, 8, 4, 4> >("fft n10 w4, 8 8 4 4");
  failed += check<Fft, 10, 4, Stages<2, 8, 8, 8> >("fft n10 w4, 2 8 8 8");
  failed += check<Fft, 10, 5, Stages<4, 8, 4, 8> >("fft n10 w5, 4 8 4 8");
  failed += check<Fft, 10, 4, Stages<2, 4, 8, 2, 8> >("fft n10 w4, 2 4 8 2 8");
  failed += check<Hadamard, 10, 4, Radix<4> >("fht n10 w4, radix 4");
  failed += check<Hadamard, 10, 4, Radix<8> >("fht n10 w4, radix 8");
  failed += check<Hadamard, 6, 2, Radix<4> >("fht n6 w2, radix 4");
  failed += check<Hadamard, 9, 3, Radix<8> >("fht n9 w3, radix 8");
  failed += check<Hadamard, 13, 5, Radix<8> >("fht n13 w5, radix 8");
  failed += check<Hadamard, 10, 4, Stages<8, 8, 4, 4> >("fht n10 w4, 8 8 4 4");
  return failed;
}
