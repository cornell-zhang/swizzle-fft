// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Testbench for the extracted FlexLLM FHT kernels: compares every output with
// a double-precision Walsh-Hadamard transform in natural (Sylvester) order.
// Define FHT_TB_PREF to test the prefill kernel; the default is decode.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "fht_top.h"

#ifndef TB_TRANSFORMS
#define TB_TRANSFORMS 3
#endif

static std::vector<double> reference(const std::vector<double>& x) {
  std::vector<double> y(x);
  for (int h = 1; h < FHT_N; h *= 2)
    for (int i = 0; i < FHT_N; i += 2 * h)
      for (int j = i; j < i + h; j++) {
        double a = y[j], b = y[j + h];
        y[j] = a + b;
        y[j + h] = a - b;
      }
  const double scale = static_cast<double>(static_cast<FHT_T>(FHT_SCALE));
  for (int i = 0; i < FHT_N; i++) y[i] /= scale;
  return y;
}

static double input_value() { return (std::rand() % 2001 - 1000) / 1000.0; }

int main() {
  std::srand(1);
  fht_stream_t in("in"), out("out");
  double max_err = 0.0, max_ref = 0.0;

#ifdef FHT_TB_PREF
  // FHT_PAR tokens per block; beat i carries element i of each token.
  const int blocks = TB_TRANSFORMS;
  std::vector<std::vector<std::vector<double> > > x(
      blocks, std::vector<std::vector<double> >(FHT_PAR, std::vector<double>(FHT_N)));
  for (int b = 0; b < blocks; b++)
    for (int i = 0; i < FHT_N; i++) {
      fht_beat_t beat;
      for (int k = 0; k < FHT_PAR; k++) {
        x[b][k][i] = input_value();
        beat[k] = static_cast<FHT_T>(x[b][k][i]);
      }
      in.write(beat);
    }
  flexllm_pref_fht(in, out, blocks * FHT_PAR);
  for (int b = 0; b < blocks; b++) {
    std::vector<std::vector<double> > y(FHT_PAR);
    for (int k = 0; k < FHT_PAR; k++) y[k] = reference(x[b][k]);
    for (int i = 0; i < FHT_N; i++) {
      fht_beat_t beat = out.read();
      for (int k = 0; k < FHT_PAR; k++) {
        max_err = std::fmax(max_err, std::fabs(static_cast<double>(beat[k]) - y[k][i]));
        max_ref = std::fmax(max_ref, std::fabs(y[k][i]));
      }
    }
  }
#else
  // One transform per call; lane k of beat i is element k * R + i.
  const int R = FHT_N / FHT_PAR;
  for (int t = 0; t < TB_TRANSFORMS; t++) {
    std::vector<double> x(FHT_N);
    for (int i = 0; i < FHT_N; i++) x[i] = input_value();
    for (int i = 0; i < R; i++) {
      fht_beat_t beat;
      for (int k = 0; k < FHT_PAR; k++) beat[k] = static_cast<FHT_T>(x[k * R + i]);
      in.write(beat);
    }
    flexllm_dec_fht(in, out);
    std::vector<double> y = reference(x);
    for (int i = 0; i < R; i++) {
      fht_beat_t beat = out.read();
      for (int k = 0; k < FHT_PAR; k++) {
        max_err = std::fmax(max_err, std::fabs(static_cast<double>(beat[k]) - y[k * R + i]));
        max_ref = std::fmax(max_ref, std::fabs(y[k * R + i]));
      }
    }
  }
#endif

  const bool leftover = !in.empty() || !out.empty();
  const bool pass = !leftover && max_err <= 1e-4 * std::fmax(1.0, max_ref);
  std::printf("N=%d PAR=%d transforms=%d max_abs_err=%.3e (max |ref|=%.3f) %s\n",
              FHT_N, FHT_PAR, TB_TRANSFORMS, max_err, max_ref, pass ? "PASS" : "FAIL");
  return pass ? 0 : 1;
}
