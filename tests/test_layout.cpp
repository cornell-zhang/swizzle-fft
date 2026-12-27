// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Checks of the layout algebra (include/swizzle/layout.h). The rank test
// serves() is compared with a direct count of the banks that every cycle of a
// pattern touches, for all sizes up to N = 1024 and W = 256. With EXPECT_REJECTED the file
// instantiates a stage buffer check with a cyclic map and must not compile.
#include <cstdio>

#include "swizzle/layout.h"

using namespace swizzle;

#ifdef EXPECT_REJECTED
static_assert(f2::serves(f2::cyclic_map(2), f2::stage_pattern(2, 2)),
              "layout conflicts on the butterfly reads");
#endif

// Compile-time contracts of the three buffer types for one configuration.
static_assert(f2::serves(f2::stage_map(5, 9), f2::write_pattern(5)), "stage writes");
static_assert(f2::serves(f2::stage_map(5, 9), f2::stage_pattern(5, 9)), "stage reads");
static_assert(f2::serves(f2::radix_map(5, 10, 3), f2::radix_pattern(5, 10, 3)), "radix-8 reads");
static_assert(f2::serves(f2::bitrev_map(10, 5), f2::bitrev_pattern(10, 5)), "reversed reads");
static_assert(!f2::serves(f2::cyclic_map(5), f2::stage_pattern(5, 9)), "cyclic must conflict");

// Largest number of accesses that one cycle sends to one bank.
static unsigned worst_load(const f2::BankMap& map, const f2::Pattern& p, unsigned n) {
  unsigned worst = 0;
  for (unsigned base = 0; base < (1u << n); base++) {
    unsigned load[1u << f2::kMaxBankBits] = {};
    for (unsigned c = 0; c < (1u << p.dim); c++) {
      unsigned x = base;
      for (int i = 0; i < p.dim; i++)
        if ((c >> i) & 1u) x ^= p.basis[i];
      const unsigned l = ++load[f2::bank(map, x)];
      if (l > worst) worst = l;
    }
  }
  return worst;
}

int main() {
  unsigned checks = 0, failures = 0;
  const auto check = [&](const f2::BankMap& map, const f2::Pattern& p, int n, bool expect) {
    const bool rank_test = f2::serves(map, p);
    const bool counted = worst_load(map, p, n) == 1;
    checks++;
    if (rank_test != counted || rank_test != expect) failures++;
  };
  for (int n = 2; n <= 10; n++) {
    for (int w = 1; w < n && w <= f2::kMaxBankBits; w++) {
      for (int s = w; s < n; s++) {
        check(f2::stage_map(w, s), f2::write_pattern(w), n, true);
        check(f2::stage_map(w, s), f2::stage_pattern(w, s), n, true);
        check(f2::cyclic_map(w), f2::stage_pattern(w, s), n, false);
        check(f2::all_stage_map(n, w), f2::stage_pattern(w, s), n, true);
      }
      for (int k = 1; k <= w && n - k >= w; k++) {
        check(f2::radix_map(w, n, k), f2::write_pattern(w), n, true);
        check(f2::radix_map(w, n, k), f2::radix_pattern(w, n, k), n, true);
      }
      check(f2::bitrev_map(n, w), f2::write_pattern(w), n, true);
      check(f2::bitrev_map(n, w), f2::bitrev_pattern(n, w), n, true);
    }
  }
  std::printf("layout: %u map and pattern pairs, rank test against bank counts, %s\n", checks,
              failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
