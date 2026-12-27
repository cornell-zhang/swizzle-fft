// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

#include "fht.h"
#include "fht_normalize.h"
#include "swizzle/butterfly.h"
#include "swizzle/iterative.h"

// SWZ_W values per beat, 2*SWZ_W banks, SWZ_W butterflies.
void fht_iter(fht_stream_t& in, fht_stream_t& out) {
  swizzle::iterative_transform<swizzle::Hadamard, SWZ_LOG2N, SWZ_LOG2W + 1, SWZ_BATCH, FhtFinish>(
      in, out);
}
