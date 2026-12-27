// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Testbench for the Hadamard kernels: compares every output with a
// double-precision transform in natural order. Define SWZ_STREAM to test
// fht_stream or SWZ_ITER to test fht_iter; the default is fht_banked. With SWZ_TB_LANE_MAJOR the stimulus
// uses the convention "lane k of beat i is element k*N/W + i".
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "fht.h"

static std::vector<double> hadamard(std::vector<double> y) {
  for (unsigned h = 1; h < SWZ_N; h *= 2)
    for (unsigned i = 0; i < SWZ_N; i += 2 * h)
      for (unsigned j = i; j < i + h; j++) {
        const double a = y[j], b = y[j + h];
        y[j] = a + b;
        y[j + h] = a - b;
      }
#ifdef SWZ_FHT_NORMALIZE
  for (unsigned i = 0; i < SWZ_N; i++) y[i] /= std::sqrt(static_cast<double>(SWZ_N));
#endif
  return y;
}

static unsigned element_of(unsigned beat, unsigned lane) {
#ifdef SWZ_TB_LANE_MAJOR
  return lane * SWZ_R + beat;
#else
  return beat * SWZ_W + lane;
#endif
}

int main() {
  std::srand(1);
  fht_stream_t in("in"), out("out");
  double max_err = 0.0, max_ref = 0.0;
  for (int launch = 0; launch < 2; launch++) {
    std::vector<std::vector<double> > x(SWZ_BATCH, std::vector<double>(SWZ_N));
    for (unsigned k = 0; k < SWZ_BATCH; k++)
      for (unsigned t = 0; t < SWZ_R; t++) {
        fht_beat_t beat;
        for (unsigned l = 0; l < SWZ_W; l++) {
          const double v = (std::rand() % 2001 - 1000) / 1000.0;
          x[k][element_of(t, l)] = v;
          beat.lane[l] = static_cast<float>(v);
        }
        in.write(beat);
      }
#if defined(SWZ_STREAM)
    fht_stream(in, out);
#elif defined(SWZ_ITER)
    fht_iter(in, out);
#else
    fht_banked(in, out);
#endif
    for (unsigned k = 0; k < SWZ_BATCH; k++) {
      const std::vector<double> y = hadamard(x[k]);
      for (unsigned t = 0; t < SWZ_R; t++) {
        const fht_beat_t beat = out.read();
        for (unsigned l = 0; l < SWZ_W; l++) {
          const double ref = y[element_of(t, l)];
          max_err = std::fmax(max_err, std::fabs(beat.lane[l] - ref));
          max_ref = std::fmax(max_ref, std::fabs(ref));
        }
      }
    }
  }
  const bool pass = in.empty() && out.empty() && max_err <= 1e-4 * std::fmax(1.0, max_ref);
  std::printf("fht N=%u W=%u batch=%d max_abs_err=%.3e (max |ref|=%.2f) %s\n", SWZ_N, SWZ_W,
              SWZ_BATCH, max_err, max_ref, pass ? "PASS" : "FAIL");
  return pass ? 0 : 1;
}
