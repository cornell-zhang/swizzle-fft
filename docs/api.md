# API Reference

All names are in the namespace `swizzle`. Add `include/` to the include path and include the headers you use.

* [Types](#types)
* [Pipelines](#pipelines): `banked_pipeline`, `stream_pipeline`, `stream_radix_pipeline`, `iterative_transform`
* [Radix plans](#radix-plans): `Radix`, `Stages`
* [Transforms](#transforms): `Fft`, `Hadamard`, `Ntt`
* [Output order](#output-order): `bitrev_reorder`, `beat_reorder`
* [Buffers](#buffers): `StageBuffer`, `RadixBuffer`, `transposition`
* [Layouts](#layouts): `f2::serves` and the bank maps
* [Macros](#macros)

The ready-made top-level functions, such as `fft_stream`, are in [Kernels](kernels.md).

**Common parameters**

| Parameter | Meaning |
| --- | --- |
| `BF` | The transform: `Fft`, `Hadamard`, or `Ntt<Q>` |
| `LOG2N` | log2 of the transform size *N* |
| `LOG2W` | log2 of the number of lanes *W*, the values per cycle. 1 <= `LOG2W` < `LOG2N` and *W* <= 256 |
| `BATCH` | Transforms that one call processes back to back |
| `BEATS` | Beats per call: `BATCH` * *N* / *W* |
| `PLAN` | The [radix plan](#radix-plans) |

Every template checks its parameters with `static_assert`, so an unsupported combination does not compile.


## Types

`#include "swizzle/common.h"`

```cpp
template <typename T, int W> struct Beat { T lane[W]; };   // the W values of one cycle
struct cfloat { float re; float im; };                     // complex FP32
```

Every pipeline reads and writes `hls::stream<Beat<T, W> >`. Lane *l* of input beat *t* holds element *tW* + *l*.


## Pipelines

Call the first three from a function with `#pragma HLS dataflow`. One call reads and writes `BEATS` beats and starts a new transform every *N*/*W* cycles.

### banked_pipeline

`#include "swizzle/pipeline_banked.h"`

```cpp
template <typename BF, int LOG2N, int LOG2W, int BATCH>
void banked_pipeline(hls::stream<Beat<T, W> >& in, hls::stream<Beat<T, W> >& out);          // radix 2

template <typename BF, int LOG2N, int LOG2W, int BATCH, typename PLAN>
void banked_pipeline(hls::stream<Beat<T, W> >& in, hls::stream<Beat<T, W> >& out);
```

One banked buffer and one row of butterflies per stage. Every radix *P* of the plan needs *P* <= *W* and *N*/*P* >= *W*. `T` is `BF::value_type`.

### stream_pipeline

`#include "swizzle/pipeline_stream.h"`

```cpp
template <typename BF, int LOG2N, int LOG2W, int BATCH>
void stream_pipeline(hls::stream<Beat<T, W> >& in, hls::stream<Beat<T, W> >& out);          // radix 2
```

Delay lines that shrink from stage to stage instead of banked buffers.

### stream_radix_pipeline

`#include "swizzle/stream_radix.h"`

```cpp
template <typename BF, int LOG2N, int LOG2W, int BATCH, typename PLAN>
void stream_radix_pipeline(hls::stream<Beat<T, W> >& in, hls::stream<Beat<T, W> >& out);
```

The streaming pipeline with a radix plan, for `Fft` and `Hadamard`. Every radix must be at most *W*. Follow it with a reorder that uses `StreamRadixOrder` with the same plan.

### iterative_transform

`#include "swizzle/iterative.h"`

```cpp
template <typename BF, int LOG2N, int LOG2W, int BATCH, typename OUT>
void iterative_transform(hls::stream<Beat<T, W / 2> >& in, hls::stream<Beat<T, W / 2> >& out);
```

One row of *W*/2 butterflies computes all stages, for `Hadamard` only. Here `LOG2W` is log2 of the number of **banks**, and the streams carry *W*/2 values per beat. Input and output are in natural order. A transform takes (log2 *N* + 4) *N*/*W* cycles plus the pipeline depth of every pass. `OUT` is applied to every output:

```cpp
struct Identity { static float apply(float v) { return v; } };
```


## Radix plans

`#include "swizzle/plan.h"` (included by the pipelines)

```cpp
template <int RADIX> struct Radix;         // the same radix in every stage
template <int... RADICES> struct Stages;   // one radix per stage, first stage first
```

`Fft` supports radix 2, 4, and 8. See [Choosing the radix](radix.md) for examples, constraints, and costs.


## Transforms

| Type | Header | Element | Transform |
| --- | --- | --- | --- |
| `Fft` | `butterfly.h` | `cfloat` | forward FFT |
| `Hadamard` | `butterfly.h` | `float` | Walsh-Hadamard transform |
| `Ntt<Q, PSI = 0>` | `ntt.h` | `ap_uint<K>`, *K* = bits of `Q` | forward negacyclic NTT modulo `Q` |

None of them scales the result.

`Ntt` needs a prime `Q` = *k* 2<sup>*m*</sup> + 1 below 2<sup>32</sup> with *k* < 2<sup>*m*</sup>, and 2*N* must divide `Q` - 1. All inputs must be below `Q`. `PSI` is a primitive 2*N*-th root of unity. With 0, the library derives one. The pipelines support `Ntt` in radix 2.

You can write [your own](custom_designs.md#your-own-butterfly).


## Output order

The pipelines leave their results in the order that needs no extra memory. Add the reorder from this table if you need natural order:

| Pipeline | `Fft` | `Hadamard` | `Ntt` |
| --- | --- | --- | --- |
| `banked_pipeline` | `bitrev_reorder`, `IdentityOrder` | none needed | none needed |
| `stream_pipeline` | `bitrev_reorder`, `StreamOrder` | `beat_reorder`, `StreamOrder` | `beat_reorder`, `StreamOrder` |
| `stream_radix_pipeline` | `bitrev_reorder`, `StreamRadixOrder<LOG2N, LOG2W, PLAN>` | `beat_reorder`, `StreamRadixOrder<LOG2N, LOG2W, PLAN>` | |

For `Ntt`, this gives the bit-reversed order of the Kyber and Dilithium reference code, which is the usual order for NTT results.

`#include "swizzle/reorder.h"`

```cpp
template <typename T, int LOG2N, int LOG2W, typename ORDER, unsigned BEATS>
void bitrev_reorder(hls::stream<Beat<T, W> >& in, hls::stream<Beat<T, W> >& out);

template <typename T, int LOG2N, int LOG2W, typename ORDER, unsigned BEATS>
void beat_reorder(hls::stream<Beat<T, W> >& in, hls::stream<Beat<T, W> >& out);
```

`bitrev_reorder` applies a bit reversal to the whole index. `beat_reorder` only permutes beats, so no value changes its lane. Both store 2*N* values and add a latency of about *N*/*W* cycles. The last argument is the number of beats per call, not `BATCH`.


## Buffers

These are the parts of the pipelines, for use in [your own designs](custom_designs.md).

### StageBuffer

`#include "swizzle/stage_buffer.h"`

```cpp
template <typename T, int LOG2W, int S> struct StageBuffer {
  enum { W, H, LAG, ... };                       // lanes, W/2, beats from a write to the first read
  void write(unsigned t, const T v[W]);          // beat t of the natural-order stream
  void read(unsigned c, T lo[H], T hi[H]);       // butterflies c*H .. c*H + H-1, hi[m] is 2^S above lo[m]
  void read_row(unsigned t, T v[W]);             // beat t as it was written
};
```

*W* banks with 2<sup>`S`+2</sup> values in total, for butterflies of stride 2<sup>`S`</sup>. Needs `S` >= `LOG2W`: partners closer than *W* share a beat and need no buffer. In every cycle it accepts one `write` and one `read`. Read beat *c* no earlier than in cycle *c* + `LAG`, and call `read` before `write` in the loop body.

### RadixBuffer

`#include "swizzle/radix_buffer.h"`

```cpp
template <typename T, int LOG2W, int LOG2N, int K> struct RadixBuffer {
  enum { W, P, M, LAG, ... };                    // lanes, 2^K operands, W/P butterflies per beat
  void write(unsigned t, const T v[W]);
  void read(unsigned c, T op[P][M]);             // op[i][m] is operand i of butterfly c*M + m
};
```

The same for radix 2<sup>`K`</sup>. The operands of a butterfly are *N*/*P* apart. Needs `K` <= `LOG2W` <= `LOG2N` - `K`.

### transposition

`#include "swizzle/transposition.h"`

```cpp
template <typename T, int LOG2W, int LOG2D, unsigned BEATS, int LANE_BIT = LOG2W - 1>
void transposition(hls::stream<Beat<T, W> >& in, hls::stream<Beat<T, W> >& out);
```

Brings values that are *D* = 2<sup>`LOG2D`</sup> beats apart in one lane into the same beat, on two lanes that are 2<sup>`LANE_BIT`</sup> apart. It stores *W* *D* values and adds *D* beats of latency. `BEATS` must be a multiple of 2*D*.


## Layouts

`#include "swizzle/layout.h"`, namespace `swizzle::f2`. All functions are `constexpr`.

```cpp
struct BankMap { int bits; unsigned row[8]; };       // bank bit i is the parity of (row[i] & x)
struct Pattern { int dim;  unsigned basis[8]; };     // the index bits that vary within a cycle

constexpr unsigned bank(const BankMap& map, unsigned x);                 // bank of element x
constexpr bool serves(const BankMap& map, const Pattern& pattern);       // true if conflict-free
```

| Bank map | Purpose |
| --- | --- |
| `cyclic_map(w)` | *x* mod *W* |
| `stage_map(w, s)` | butterflies of stride 2<sup>*s*</sup> |
| `radix_map(w, n, k)` | radix-2<sup>*k*</sup> butterflies with operands *N*/2<sup>*k*</sup> apart |
| `all_stage_map(n, w)` | all radix-2 strides with one map |
| `bitrev_map(n, w)` | bit reversal |

The matching patterns are `write_pattern(w)`, `stage_pattern(w, s)`, `radix_pattern(w, n, k)`, and `bitrev_pattern(n, w)`. Arguments are log2 values. [Your own layout](custom_designs.md#your-own-layout) shows how to check a new map.


## Macros

Define these for the whole design, for example with `-cflags` of `add_files`.

| Macro | Values | Effect |
| --- | --- | --- |
| `SWIZZLE_PIPELINE_STYLE` | `flp` (default), `frp`, `stp` | style of all pipelined loops |
| `SWIZZLE_DSP_ADDSUB` | defined or not | FP32 additions in DSPs instead of LUTs |
| `SWIZZLE_FMUL_IMPL` | `maxdsp`, `fulldsp`, `meddsp`, `nodsp` | FP32 multiplier: 3 DSPs with `maxdsp`, 2 with `fulldsp` |

The `SWZ_` macros configure the [kernels](kernels.md#build-options) only.
