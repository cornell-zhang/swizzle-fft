#!/usr/bin/env python3
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Exhaustive small-size checks of Theorem 1 and its instances in Section 3.

Bank bits are bit masks over the index bits. A pattern is the set of index bits
that vary within one beat. A map serves a pattern if the columns of the map at
these bits are linearly independent over F2 (Eq. 1).
"""
import itertools
import sys


def rank(vectors):
    basis = []
    for v in vectors:
        for b in basis:
            v = min(v, v ^ b)
        if v:
            basis.append(v)
    return len(basis)


def serves(rows, pattern):
    return rank([sum(((r >> c) & 1) << i for i, r in enumerate(rows)) for c in pattern]) == len(pattern)


def gates(rows):
    return sum(bin(r).count("1") - 1 for r in rows)


def construction(u, v):
    """The bank map of Theorem 1 for the producer pattern u and the consumer pattern v."""
    return [1 << i for i in sorted(u & v)] + [(1 << a) | (1 << b) for a, b in zip(sorted(u - v), sorted(v - u))]


def theorem(max_n=7, max_search=12):
    valid = searches = 0
    for n in range(2, max_n + 1):
        for w in range(1, n):
            for u in map(frozenset, itertools.combinations(range(n), w)):
                for v in map(frozenset, itertools.combinations(range(n), w)):
                    rows, k = construction(u, v), len(u - v)
                    offset = [1 << i for i in range(n) if i not in u]
                    assert serves(rows, u) and serves(rows, v), (n, u, v)
                    assert rank(rows + offset) == n, (n, u, v)      # invertible
                    assert gates(rows) == k
                    valid += 1
                    if k and n * w <= max_search:                   # no cheaper map exists
                        for other in itertools.product(range(1, 1 << n), repeat=w):
                            assert gates(other) >= k or not (serves(other, u) and serves(other, v)), (n, u, v)
                        searches += 1
    print("Theorem 1: %d pattern pairs (n <= %d) conflict-free, invertible, with k XOR gates" % (valid, max_n))
    print("           %d exhaustive searches find no bank map with fewer gates" % searches)


def instances(max_n=10):
    count = 0
    for n in range(2, max_n + 1):
        for w in range(1, n):
            write = frozenset(range(w))
            for s in range(w, n):                                   # a stage of stride 2^s >= W
                read = frozenset(range(w - 1)) | {s}
                assert gates(construction(write, read)) == 1
                # no selection of w index bits serves both, so neither cyclic nor block partitioning does
                assert not any(serves([1 << i for i in bits], write) and serves([1 << i for i in bits], read)
                               for bits in itertools.combinations(range(n), w))
                count += 1
            reversed_read = frozenset(range(n - w, n))
            assert gates(construction(write, reversed_read)) == min(w, n - w)
            folded = [1 << i for i in range(w - 1)] + [sum(1 << i for i in range(w - 1, n))]
            assert gates(folded) == n - w and serves(folded, write)
            assert all(serves(folded, frozenset(range(w - 1)) | {s}) for s in range(w, n))
    print("Stages:    1 XOR for each of %d (n, w, s), where no bit selection serves both patterns" % count)
    print("Reversal:  min(w, n - w) XORs. One map for all stages: n - w XORs")


if __name__ == "__main__":
    theorem()
    instances()
    print("PASS")
    sys.exit(0)
