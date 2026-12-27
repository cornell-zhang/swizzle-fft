# Figure 2: Pipeline Structure and Transposition

Figure 2 is a drawing. This folder connects its three parts to the code and checks the numbers that Section 4.3 states about them.

| Part | Shows | Code |
| --- | --- | --- |
| (a) | HP-FFT's stages with ping-pong arrays | [HP-FFT](../baselines/README.md#hp-fft), `upstream/n<N>/UF<UF>/FFT.cpp` |
| (b) | streaming pipeline: a transposition before each stage, and the final reorder | `stream_pipeline` in [`pipeline_stream.h`](../../include/swizzle/pipeline_stream.h), `bitrev_reorder` in [`reorder.h`](../../include/swizzle/reorder.h) |
| (c) | delay-switch-delay element | `transposition` in [`transposition.h`](../../include/swizzle/transposition.h) |

The program [`transpositions.cpp`](transpositions.cpp) streams element indices through the transpositions of the library and checks:

* **(b)** Before the stage of stride 2<sup>s</sup>, lanes *l* and *l + W/2* hold elements 2<sup>s</sup> apart, the delays halve from *N*/(2*W*) to 1, and all delays together store 1.5*N* - *W* samples.
* **(c), Proposition 1.** One element with delay *d* = 2<sup>h</sup> exchanges the top lane bit with bit *h* of the beat number. The program checks every *W* and *d* for five transform sizes up to *N* = 1,024.

```bash
sh artifact/figure2/run.sh
```

## Expected result (a few seconds)

```
(b) N = 16, W = 4:
  T0: delay   2 beats, stores    8 samples, lanes (l, l + W/2) hold butterflies of stride 8
  T1: delay   1 beats, stores    4 samples, lanes (l, l + W/2) hold butterflies of stride 4
  restore: delay 2 beats, stores 8 samples, each beat holds 4 consecutive samples
  delay storage 20 samples, 1.5N - W = 20
(b) N = 1024, W = 32:
  T0: delay  16 beats, stores  512 samples, lanes (l, l + W/2) hold butterflies of stride 512
  T1: delay   8 beats, stores  256 samples, lanes (l, l + W/2) hold butterflies of stride 256
  T2: delay   4 beats, stores  128 samples, lanes (l, l + W/2) hold butterflies of stride 128
  T3: delay   2 beats, stores   64 samples, lanes (l, l + W/2) hold butterflies of stride 64
  T4: delay   1 beats, stores   32 samples, lanes (l, l + W/2) hold butterflies of stride 32
  restore: delay 16 beats, stores 512 samples, each beat holds 32 consecutive samples
  delay storage 1504 samples, 1.5N - W = 1504
(c) Proposition 1 and the pipelines above: 99 checks, PASS
```
