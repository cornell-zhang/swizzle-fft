# SwizzleFFT Documentation

* [Getting started](getting_started.md): run the tests, synthesize a kernel, read its results.
* [Kernels](kernels.md): the FFT, FHT, and NTT kernels, their stream formats, and all build options.
* [Radix](radix.md): how to choose the radix of a kernel or of every stage, with constraints and costs.
* [API reference](api.md): every public type and function, with parameters, orders, and constraints.
* [Library](library.md): the ideas behind the layouts, buffers, transpositions, and pipelines.
* [Custom designs](custom_designs.md): a stage buffer in your own loop, your own butterfly, your own layout.

The [artifact guide](../artifact/README.md) explains how to reproduce the results of the paper.
