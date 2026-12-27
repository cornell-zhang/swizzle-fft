// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Testbench of the HP-FFT baseline: TB_TRANSFORMS random transforms, back to
// back, through FFT_TOP. The outputs are checked against a double-precision DFT
// in C simulation. In RTL simulation the flow reads the stream data from the
// waveform and checks it again (scripts/flows.py).
#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>

#include "FFT.h"

#ifndef TB_TRANSFORMS
#define TB_TRANSFORMS 33
#endif

typedef hls::vector<complex<float>, UF * 2> beat_t;

static float next_value() {
  static unsigned state = 1;
  state = state * 1664525u + 1013904223u;
  return static_cast<float>(static_cast<int>(state >> 8) - (1 << 23)) / (1 << 23);
}

int main() {
  const int beats = FFT_NUM / (UF * 2);
  const double pi = std::acos(-1.0);
  std::vector<std::complex<double> > root(FFT_NUM);
  for (int k = 0; k < FFT_NUM; k++) root[k] = std::polar(1.0, -2.0 * pi * k / FFT_NUM);

  hls::stream<beat_t> in, out;
  double max_err = 0.0, max_ref = 0.0;
  for (int b = 0; b < TB_TRANSFORMS; b++) {
    std::vector<std::complex<double> > x(FFT_NUM);
    for (int t = 0; t < beats; t++) {
      beat_t v;
      for (int u = 0; u < UF * 2; u++) {
        const float re = next_value(), im = next_value();
        v[u] = complex<float>(re, im);
        x[t * UF * 2 + u] = std::complex<double>(re, im);
      }
      in.write(v);
    }
    FFT_TOP(in, out);
    for (int t = 0; t < beats; t++) {
      const beat_t v = out.read();
      for (int u = 0; u < UF * 2; u++) {
        const unsigned k = t * UF * 2 + u;
        std::complex<double> ref = 0;
        for (unsigned i = 0; i < FFT_NUM; i++) ref += x[i] * root[(k * i) % FFT_NUM];
        max_err = std::fmax(max_err, std::abs(std::complex<double>(v[u].real(), v[u].imag()) - ref));
        max_ref = std::fmax(max_ref, std::abs(ref));
      }
    }
  }
  const bool pass = max_err <= 1e-4 * std::fmax(1.0, max_ref);
  std::printf("hpfft N=%d W=%d transforms=%d max_abs_err=%.3e (max |ref|=%.2f) %s\n", FFT_NUM, UF * 2,
              TB_TRANSFORMS, max_err, max_ref, pass ? "PASS" : "FAIL");
  return pass ? 0 : 1;
}
