// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Testbench for the FFT kernels: compares every output with a double-precision
// DFT. Define SWZ_STREAM to test fft_stream; the default is fft_banked.
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "fft.h"

typedef std::complex<double> cplx;

static std::vector<cplx> dft(const std::vector<cplx>& x) {
  const double pi = std::acos(-1.0);
  std::vector<cplx> root(SWZ_N), y(SWZ_N);
  for (unsigned k = 0; k < SWZ_N; k++) root[k] = std::polar(1.0, -2.0 * pi * k / SWZ_N);
  for (unsigned k = 0; k < SWZ_N; k++) {
    cplx acc = 0;
    for (unsigned i = 0; i < SWZ_N; i++) acc += x[i] * root[(k * i) % SWZ_N];
    y[k] = acc;
  }
  return y;
}

// Bin carried by lane `lane` of output beat `beat`.
static unsigned bin_of(unsigned beat, unsigned lane) {
#if defined(SWZ_STREAM) && !defined(SWZ_NATURAL_ORDER)
  return swizzle::bit_reverse(lane, SWZ_LOG2W) * SWZ_R + beat;
#else
  return beat * SWZ_W + lane;
#endif
}

int main() {
  std::srand(1);
  fft_stream_t in("in"), out("out");
  double max_err = 0.0, max_ref = 0.0;
  for (int launch = 0; launch < 2; launch++) {       // two calls: state must not leak
    std::vector<std::vector<cplx> > x(SWZ_BATCH, std::vector<cplx>(SWZ_N));
    for (unsigned k = 0; k < SWZ_BATCH; k++)
      for (unsigned t = 0; t < SWZ_R; t++) {
        fft_beat_t beat;
        for (unsigned l = 0; l < SWZ_W; l++) {
          const cplx v((std::rand() % 2001 - 1000) / 1000.0, (std::rand() % 2001 - 1000) / 1000.0);
          x[k][t * SWZ_W + l] = v;
          beat.lane[l].re = static_cast<float>(v.real());
          beat.lane[l].im = static_cast<float>(v.imag());
        }
        in.write(beat);
      }
#ifdef SWZ_STREAM
    fft_stream(in, out);
#else
    fft_banked(in, out);
#endif
    for (unsigned k = 0; k < SWZ_BATCH; k++) {
      const std::vector<cplx> y = dft(x[k]);
      for (unsigned t = 0; t < SWZ_R; t++) {
        const fft_beat_t beat = out.read();
        for (unsigned l = 0; l < SWZ_W; l++) {
          const cplx ref = y[bin_of(t, l)];
          max_err = std::fmax(max_err, std::abs(cplx(beat.lane[l].re, beat.lane[l].im) - ref));
          max_ref = std::fmax(max_ref, std::abs(ref));
        }
      }
    }
  }
  const bool pass = in.empty() && out.empty() && max_err <= 1e-4 * std::fmax(1.0, max_ref);
  std::printf("fft N=%u W=%u batch=%d max_abs_err=%.3e (max |ref|=%.2f) %s\n", SWZ_N, SWZ_W,
              SWZ_BATCH, max_err, max_ref, pass ? "PASS" : "FAIL");
  return pass ? 0 : 1;
}
