// Copyright SwizzleFFT authors.
// SPDX-License-Identifier: MIT

#include "fht.h"
#include "fht_normalize.h"
#include "swizzle/butterfly.h"
#include "swizzle/iterative.h"

#if SWZ_RADIX != 2
#error "fht_iter supports radix 2 only (docs/radix.md)"
#endif

// SWZ_W values per beat, 2*SWZ_W banks, SWZ_W butterflies.
void fht_iter(fht_stream_t& in, fht_stream_t& out) {
  swizzle::iterative_transform<swizzle::Hadamard, SWZ_LOG2N, SWZ_LOG2W + 1, SWZ_BATCH, FhtFinish>(
      in, out);
}
