# Custom Designs

## A stage buffer in your own loop

[`examples/stage_buffer`](../examples/stage_buffer/stage_buffer.cpp) is Listing 1 of the paper: a 16-point stage on four lanes that computes sums and differences of elements 2<sup>*S*</sup> apart.

```cpp
template <int S>
void banked_stage(hls::stream<Beat4>& in, hls::stream<Beat4>& out) {
  using Buf = swizzle::StageBuffer<float, 2, S>;
  Buf buf;
  for (unsigned t = 0; t < 4 + Buf::LAG; ++t) {
#pragma HLS pipeline II=1
    Beat4 y;
    if (t >= Buf::LAG) {                    // read beat c = t - LAG
      float lo[2], hi[2];
      buf.read(t - Buf::LAG, lo, hi);
      ...
    }
    if (t < 4) buf.write(t, in.read().lane);  // write beat t
    if (t >= Buf::LAG) out.write(y);
  }
}
```

One iteration writes beat *t* and reads beat *t* - `LAG`. Changing the stride means changing `S`. The bank map, the addresses, and the lag follow. Two rules keep the loop at II = 1:

* Call `read` before `write` in the loop body, as above. `LAG` guarantees that everything a read needs was written in an earlier iteration.
* Declare the buffer as a local variable of the process that uses it. Its constructor states the partition.

```bash
make -C examples                                          # functional simulation
vitis_hls -f examples/stage_buffer/run_hls.tcl            # synthesis and cosimulation
```

## A complete transform

[`examples/fft1024`](../examples/fft1024/fft1024.cpp) builds a 1,024-point FFT from the pipeline and reorder templates. Start from it to use other element types or batch sizes. [`examples/radix`](../examples/radix/radix.cpp) does the same for a radix plan of your choice.

## Your own butterfly

A butterfly policy is a struct with an element type and one function per kind of site. The Hadamard policy is the simplest:

```cpp
struct Hadamard {
  typedef float value_type;

  template <int LOG2N, int LOG2W, int STAGE, int M>
  static void banked(float a, float b, unsigned, float& p, float& q) {
#pragma HLS inline
    p = fadd(a, b);
    q = fsub(a, b);
  }
  // stream<...> and tail<...> with the same arguments, for the streaming pipeline
};
```

`STAGE` counts from the largest stride to the smallest. `M` is the site within the stage, a compile-time constant, so every site can have its own constants. The unsigned argument is the beat number within the transform. `Fft` in [`butterfly.h`](../include/swizzle/butterfly.h) and `Ntt` in [`ntt.h`](../include/swizzle/ntt.h) use these to build twiddle ROMs per site.

## Your own layout

For other access patterns, describe the pattern and the map as bit masks and let the compiler check them:

```cpp
#include "swizzle/layout.h"
using namespace swizzle::f2;

// 8 banks. Writes vary index bits 0-2, reads vary bits 0, 4, and 5.
constexpr BankMap map = {3, {1u << 0, 1u << 1 | 1u << 4, 1u << 2 | 1u << 5}};
constexpr Pattern writes = {3, {1u << 0, 1u << 1, 1u << 2}};
constexpr Pattern reads = {3, {1u << 0, 1u << 4, 1u << 5}};
static_assert(serves(map, writes) && serves(map, reads), "bank conflict");
```

The rule behind this map is general. Index bits that vary in both patterns become bank bits directly. Each remaining bit of one pattern is XORed with a remaining bit of the other. The index bits that do not vary in the writes form the address within the bank.
