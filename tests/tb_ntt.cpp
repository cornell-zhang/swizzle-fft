// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Checks the NTT kernels against the definition
//   X[i] = sum_j a[j] * psi^((2i+1)*j) mod Q,
// with X[bitrev(p)] expected at output position p. Two launches of SWZ_BATCH
// transforms each, so state carried between calls is exercised.
#include <cstdio>
#include <vector>

#include "ntt.h"

#ifdef SWZ_STREAM
#define KERNEL ntt_stream
#else
#define KERNEL ntt_banked
#endif

typedef unsigned long long u64;

static u64 rng_state = 0x9e3779b97f4a7c15ULL;
static u64 next_random() {
  rng_state ^= rng_state << 13;
  rng_state ^= rng_state >> 7;
  rng_state ^= rng_state << 17;
  return rng_state;
}

int main() {
  const u64 q = SWZ_Q;
  const u64 psi = ntt_policy_t::psi(SWZ_LOG2N);
  std::vector<u64> power(2 * SWZ_N);            // psi^e for e < 2N
  power[0] = 1;
  for (unsigned e = 1; e < 2 * SWZ_N; e++) power[e] = power[e - 1] * psi % q;
  if (power[SWZ_N] != q - 1) {
    std::printf("FAIL: psi is not a primitive 2N-th root of unity\n");
    return 1;
  }

  unsigned long errors = 0;

  // Modular arithmetic at the corners and at random points: the reduction
  // returns b*w*k^2 mod Q in [0, Q) and the butterfly returns a +- t mod Q.
  const u64 k2 = ntt_policy_t::kc() * ntt_policy_t::kc() % q;
  const u64 corner[] = {0, 1, 2, q / 2, q - 2, q - 1};
  for (int i = 0; i < 200000; i++) {
    const u64 a = i < 36 ? corner[i % 6] : next_random() % q;
    const u64 b = i < 36 ? corner[i / 6] : next_random() % q;
    const u64 w = i < 36 ? q - 1 - (i % 3) : next_random() % q;
    if ((u64)ntt_policy_t::mulred(b, w) != b * w % q * k2 % q) errors++;
    if ((u64)ntt_policy_t::mulred(a, b) != a * b % q * k2 % q) errors++;
    ntt_coef_t s, d;
    ntt_policy_t::butterfly(a, b, w, s, d);
    const u64 t = b * w % q * k2 % q;
    if ((u64)s != (a + t) % q || (u64)d != (a + q - t) % q) errors++;
  }
  if (errors) {
    std::printf("FAIL: Q=%llu, %lu modular arithmetic mismatches\n", q, errors);
    return 1;
  }

  for (int launch = 0; launch < 2; launch++) {
    std::vector<u64> a(SWZ_BATCH * SWZ_N);
    ntt_stream_t in, out;
    for (unsigned t = 0; t < SWZ_BEATS; t++) {
      ntt_beat_t beat;
      for (unsigned l = 0; l < SWZ_W; l++) {
        // extremes first, to exercise the reduction bounds
        const unsigned i = t * SWZ_W + l;
        const u64 v = (launch == 0 && i < SWZ_N) ? (i % 2 ? q - 1 : (i % 4 ? 0 : q - 1 - i))
                                                 : next_random() % q;
        a[i] = v;
        beat.lane[l] = v;
      }
      in.write(beat);
    }
    KERNEL(in, out);
    for (unsigned t = 0; t < SWZ_BEATS; t++) {
      const ntt_beat_t beat = out.read();
      const unsigned transform = t / SWZ_R;
      for (unsigned l = 0; l < SWZ_W; l++) {
        const unsigned p = (t % SWZ_R) * SWZ_W + l;
        const unsigned i = swizzle::bit_reverse(p, SWZ_LOG2N);
        u64 expect = 0;
        for (unsigned j = 0; j < SWZ_N; j++) {
          expect = (expect + a[transform * SWZ_N + j] *
                                 power[(u64)(2 * i + 1) * j % (2 * SWZ_N)]) % q;
        }
        if ((u64)beat.lane[l] != expect) errors++;
      }
    }
    if (!out.empty()) errors++;
  }
  if (errors) {
    std::printf("FAIL: N=%u W=%u Q=%llu, %lu mismatches\n", SWZ_N, SWZ_W, q, errors);
    return 1;
  }
  std::printf("PASS: N=%u W=%u Q=%llu, %u transforms\n", SWZ_N, SWZ_W, q, 2 * SWZ_BATCH);
  return 0;
}
