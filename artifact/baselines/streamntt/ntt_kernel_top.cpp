// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Kernel-level wrapper (NOT part of StreamNTT). One NTT instance, stream ports only.
// It includes the authors generated ntt.cpp unchanged and re-exposes ntt_core
// behind by-reference stream-array ports so that TAPA can use it as the top task.
#include "ntt.cpp"

void ntt_kernel(tapa::istreams<Data2, BU>& core_istreams,
                tapa::ostreams<Data2, BU>& core_ostreams) {
  tapa::task().invoke<tapa::detach>(ntt_core, core_istreams, core_ostreams);
}
