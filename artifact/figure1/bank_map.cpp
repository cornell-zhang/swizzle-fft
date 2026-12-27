// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Figure 1: bank assignments of a 16-point, stride-4 stage with W = 4 banks,
// computed from the library's layout functions (include/swizzle/layout.h), and
// the banks that one write beat and one butterfly read touch.
#include <cstdio>
#include <initializer_list>

#include "swizzle/layout.h"

using namespace swizzle::f2;

enum { kLog2N = 4, kLog2W = 2, kStrideBit = 2, N = 1 << kLog2N, W = 1 << kLog2W };

static void show(const char* title, const BankMap& map) {
  int cell[N / W][W];
  for (int x = 0; x < N; x++) cell[x >> kLog2W][bank(map, x)] = x;    // offset (x2, x3)
  std::printf("%s\noffset   B0  B1  B2  B3\n", title);
  for (int a = 0; a < N / W; a++) {
    std::printf("%6d ", a);
    for (int b = 0; b < W; b++) std::printf("%4d", cell[a][b]);
    std::printf("\n");
  }
}

static int access(const char* kind, const BankMap& map, std::initializer_list<int> xs) {
  int load[W] = {}, worst = 0;
  std::printf("%s {", kind);
  const char* sep = "";
  for (int x : xs) { std::printf("%s%d", sep, x); sep = ", "; }
  std::printf("}: banks ");
  sep = "";
  for (int x : xs) {
    const int b = bank(map, x);
    std::printf("%s%d", sep, b);
    sep = ", ";
    if (++load[b] > worst) worst = load[b];
  }
  std::printf(" (%s)\n", worst == 1 ? "no conflict" : "conflict");
  return worst;
}

int main() {
  constexpr BankMap cyclic = cyclic_map(kLog2W), swizzled = stage_map(kLog2W, kStrideBit);
  static_assert(!serves(cyclic, stage_pattern(kLog2W, kStrideBit)), "cyclic banks conflict");
  static_assert(serves(swizzled, stage_pattern(kLog2W, kStrideBit)), "swizzled reads");
  static_assert(serves(swizzled, write_pattern(kLog2W)), "swizzled writes");

  show("(a) Cyclic: b = (x0, x1)", cyclic);
  const int a = access("Read ", cyclic, {0, 4, 1, 5});
  std::printf("\n");
  show("(b) Swizzled: b = (x0, x1 ^ x2)", swizzled);
  const int b = access("Read ", swizzled, {0, 4, 1, 5});
  const int c = access("Write", swizzled, {4, 5, 6, 7});
  const bool pass = a == 2 && b == 1 && c == 1;
  std::printf("%s\n", pass ? "PASS" : "FAIL");
  return pass ? 0 : 1;
}
