# Library

This page explains how the library works. The [API reference](api.md) lists all parameters and constraints.

| Header | Provides |
| --- | --- |
| [`layout.h`](../include/swizzle/layout.h) | bank maps, access patterns, and the compile-time conflict test |
| [`stage_buffer.h`](../include/swizzle/stage_buffer.h) | `StageBuffer`: banked buffer for the butterfly pairs of one stride |
| [`radix_buffer.h`](../include/swizzle/radix_buffer.h) | `RadixBuffer`: the same for radix-4 and radix-8 butterflies |
| [`transposition.h`](../include/swizzle/transposition.h) | `transposition`: streaming delay-switch-delay element |
| [`reorder.h`](../include/swizzle/reorder.h) | `bitrev_reorder`, `beat_reorder`: output reordering |
| [`butterfly.h`](../include/swizzle/butterfly.h) | policies `Fft` and `Hadamard`, floating-point operators |
| [`ntt.h`](../include/swizzle/ntt.h) | policy `Ntt<Q, PSI>` |
| [`pipeline_banked.h`](../include/swizzle/pipeline_banked.h) | `banked_pipeline` |
| [`pipeline_stream.h`](../include/swizzle/pipeline_stream.h), [`stream_radix.h`](../include/swizzle/stream_radix.h) | `stream_pipeline`, `stream_radix_pipeline` |
| [`iterative.h`](../include/swizzle/iterative.h) | `iterative_transform`: one row of butterflies on one buffer |
| [`plan.h`](../include/swizzle/plan.h) | radix plans `Radix<P>` and `Stages<P...>` |
| [`common.h`](../include/swizzle/common.h) | `Beat`, `cfloat`, pipeline style |

## Layouts

Think of an element index *x* as a vector of bits. A **linear layout** computes every bit of the bank number, and of the address within the bank, as an XOR of index bits. An **access pattern** is the set of index bits that vary among the *W* accesses of one cycle. A layout serves a pattern without conflicts exactly when the bank bits, restricted to the varying index bits, are linearly independent over F<sub>2</sub>. This is a rank computation on small matrices, and `f2::serves(map, pattern)` performs it at compile time.

A stage with butterfly partners 2<sup>*s*</sup> apart is written *W* consecutive elements at a time, so index bits 0 to *w*-1 vary, and read as *W*/2 butterflies, so bits 0 to *w*-2 and *s* vary. Cyclic partitioning uses bits 0 to *w*-1 as the bank number and sends both partners to the same bank. The swizzled layout replaces one bit:

```
bank bit w-1  =  x[w-1] ^ x[s]        all other bank bits  =  x[i]
```

One XOR separates the partners and keeps the writes distinct. It is the minimum: no selection of index bits serves both patterns ([`artifact/theorem1`](../artifact/theorem1)). [`artifact/figure1`](../artifact/figure1) prints the bank tables of a small example. Bit reversal needs min(*w*, *n*-*w*) XORs by the same construction.

## Buffers

HLS serializes accesses when it cannot see that they go to different banks, as with a bank number computed at run time. The buffers therefore iterate over the banks with constant bank numbers and swap lanes and addresses instead:

```cpp
swizzle::StageBuffer<T, LOG2W, S> buf;   // W banks for butterflies of stride 2^S
buf.write(t, v);                         // beat t of the natural-order stream
buf.read(c, lo, hi);                     // W/2 butterflies: lo[m] and hi[m] are 2^S apart
```

Each bank serves one write and one read per cycle, which fits a simple dual-port memory, so the consumer reads a transform while the producer still writes it. A read of beat *c* is valid from cycle `c + buf.LAG` on, with `LAG` = 2<sup>*s*-*w*</sup> + 1. `RadixBuffer` returns 2<sup>K</sup> operands per butterfly instead of a pair.

## Transpositions

`transposition<T, LOG2W, LOG2D, BEATS>` does the same job with delay lines. It delays half of the lanes by *D* beats, exchanges lane pairs in every other group of *D* beats, and delays the other half. Elements that were *D* beats apart then share a beat. In the streaming pipeline, the delays shrink from *N*/(2*W*) to 1. Together with the element that restores the order they store 1.5*N* - *W* samples ([`artifact/figure2`](../artifact/figure2)).

## Pipelines

A pipeline is a chain of processes in a dataflow region, connected by streams of depth 8. Each process is one loop at II = 1 over all beats of a call, so consecutive transforms follow without a gap.

```cpp
template <typename BF, int LOG2N, int LOG2W, int BATCH, typename PLAN = ...>
void banked_pipeline(hls::stream<Beat<T, W> >& in, hls::stream<Beat<T, W> >& out);

template <typename BF, int LOG2N, int LOG2W, int BATCH>
void stream_pipeline(hls::stream<Beat<T, W> >& in, hls::stream<Beat<T, W> >& out);
```

The banked pipeline has constant geometry: every stage reads pairs *N*/2 apart and writes results side by side, so all stages share one buffer type. `BF` is the butterfly policy, with `T = BF::value_type`. FFT results leave the pipelines in bit-reversed order, and `bitrev_reorder` restores the natural order. The kernels show the combinations.
