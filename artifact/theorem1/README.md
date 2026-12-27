# Theorem 1: Minimum-Cost Bank Map

The paper proves the theorem. The script [`check_theorem.py`](check_theorem.py) checks it for small sizes by enumeration:

* For all pairs of patterns on up to 7 index bits, the construction of the theorem has no conflicts, is invertible, and uses *k* XOR gates.
* For the 460 pairs that are small enough, no other bank map with fewer gates serves both patterns. The search counts gates per bank bit, and the proof in the paper also covers gates shared between bank bits.
* The special cases of Section 3.2: a stage of stride 2<sup>s</sup> >= *W* needs one XOR and no selection of index bits serves it, bit reversal needs min(*w*, *n* - *w*), and one map for all stages needs *n* - *w*.

```bash
sh artifact/theorem1/run.sh
```

## Expected result (a few seconds)

```
Theorem 1: 4692 pattern pairs (n <= 7) conflict-free, invertible, with k XOR gates
           460 exhaustive searches find no bank map with fewer gates
Stages:    1 XOR for each of 165 (n, w, s), where no bit selection serves both patterns
Reversal:  min(w, n - w) XORs. One map for all stages: n - w XORs
PASS
```
