# Figure 1: Bank Assignments

Shows where the 16 elements of a stride-4 stage with W = 4 banks go with cyclic partitioning and with the swizzled layout, and which banks a butterfly read and a write beat touch. The program [`bank_map.cpp`](bank_map.cpp) computes everything from the layout functions of the library ([`layout.h`](../../include/swizzle/layout.h)) and checks the conflicts at compile time.

```bash
sh artifact/figure1/run.sh
```

## Expected result (a few seconds)

```
(a) Cyclic: b = (x0, x1)
offset   B0  B1  B2  B3
     0    0   1   2   3
     1    4   5   6   7
     2    8   9  10  11
     3   12  13  14  15
Read  {0, 4, 1, 5}: banks 0, 0, 1, 1 (conflict)

(b) Swizzled: b = (x0, x1 ^ x2)
offset   B0  B1  B2  B3
     0    0   1   2   3
     1    6   7   4   5
     2    8   9  10  11
     3   14  15  12  13
Read  {0, 4, 1, 5}: banks 0, 2, 1, 3 (no conflict)
Write {4, 5, 6, 7}: banks 2, 3, 0, 1 (no conflict)
PASS
```
