// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Linear layouts over F2, evaluated at compile time.
//
// A bank map sends an index x to the bank whose bit i is parity(row[i] & x).
// An access pattern is the subspace spanned by the index differences among the
// accesses of one cycle. The map serves the pattern without bank conflicts if
// and only if it is injective on that subspace, which serves() decides by a
// rank computation. The buffers of this library state their layouts and
// patterns with these functions and check them with static_assert, so a
// conflicting configuration fails to compile.
#ifndef SWIZZLE_LAYOUT_H_
#define SWIZZLE_LAYOUT_H_

namespace swizzle {
namespace f2 {

enum { kMaxBankBits = 8 };

struct BankMap {
  int bits;                       // log2 of the number of banks
  unsigned row[kMaxBankBits];
};

struct Pattern {
  int dim;
  unsigned basis[kMaxBankBits];
};

constexpr unsigned parity(unsigned x) {
  unsigned p = 0;
  while (x) {
    p ^= x & 1u;
    x >>= 1;
  }
  return p;
}

constexpr unsigned bank(const BankMap& map, unsigned x) {
  unsigned b = 0;
  for (int i = 0; i < map.bits; i++) b |= parity(map.row[i] & x) << i;
  return b;
}

// True if the map sends the pattern's basis to linearly independent bank vectors.
constexpr bool serves(const BankMap& map, const Pattern& pattern) {
  unsigned reduced[kMaxBankBits] = {};
  int rank = 0;
  for (int i = 0; i < pattern.dim; i++) {
    unsigned v = bank(map, pattern.basis[i]);
    for (int j = 0; j < rank; j++) {
      if ((v ^ reduced[j]) < v) v ^= reduced[j];
    }
    if (v == 0) return false;
    reduced[rank++] = v;
  }
  return true;
}

// ------------------------------------------------------------------ bank maps

// Cyclic partitioning: bank = x mod W.
constexpr BankMap cyclic_map(int w) {
  BankMap m = {w, {}};
  for (int i = 0; i < w; i++) m.row[i] = 1u << i;
  return m;
}

// XOR swizzle for a stride-2^s stage (s >= w): bank bit w-1 is x_{w-1} ^ x_s.
constexpr BankMap stage_map(int w, int s) {
  BankMap m = cyclic_map(w);
  m.row[w - 1] |= 1u << s;
  return m;
}

// XOR swizzle for a constant-geometry radix-2^k stage of an n-bit index space
// (n - k >= w): bank bit w-k+i is x_{w-k+i} ^ x_{n-k+i} for i < k, so the top
// k index bits (the operand number of a radix-2^k butterfly) permute the top k
// bank bits. With k = 1 this is stage_map(w, n - 1).
constexpr BankMap radix_map(int w, int n, int k) {
  BankMap m = cyclic_map(w);
  for (int i = 0; i < k; i++) m.row[w - k + i] |= 1u << (n - k + i);
  return m;
}

// One map for a natural-order stream and every stage of an n-bit index space.
constexpr BankMap all_stage_map(int n, int w) {
  BankMap m = cyclic_map(w);
  for (int i = w; i < n; i++) m.row[w - 1] |= 1u << i;
  return m;
}

// Natural-order writes and bit-reversed reads: bank bit i is x_i ^ x_{i+d}.
constexpr BankMap bitrev_map(int n, int w) {
  BankMap m = cyclic_map(w);
  const int d = w > n - w ? w : n - w;
  for (int i = 0; i < w; i++) {
    if (i + d < n) m.row[i] |= 1u << (i + d);
  }
  return m;
}

// ------------------------------------------------------------ access patterns

// W consecutive elements per cycle.
constexpr Pattern write_pattern(int w) {
  Pattern p = {w, {}};
  for (int i = 0; i < w; i++) p.basis[i] = 1u << i;
  return p;
}

// W/2 butterflies of stride 2^s per cycle, in increasing base order.
constexpr Pattern stage_pattern(int w, int s) {
  Pattern p = write_pattern(w);
  p.basis[w - 1] = 1u << (s > w - 1 ? s : w - 1);
  return p;
}

// W/2^k radix-2^k butterflies per cycle: the w-k low bits of consecutive bases
// and the k high bits that number the operands x + i*2^(n-k).
constexpr Pattern radix_pattern(int w, int n, int k) {
  Pattern p = {w, {}};
  for (int i = 0; i < w - k; i++) p.basis[i] = 1u << i;
  for (int i = 0; i < k; i++) p.basis[w - k + i] = 1u << (n - k + i);
  return p;
}

// W consecutive outputs read in bit-reversed order from an n-bit index space.
constexpr Pattern bitrev_pattern(int n, int w) {
  Pattern p = {w, {}};
  for (int i = 0; i < w; i++) p.basis[i] = 1u << (n - w + i);
  return p;
}

}  // namespace f2
}  // namespace swizzle

#endif
