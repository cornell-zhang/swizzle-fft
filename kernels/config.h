// Copyright SwizzleFFT authors. All Rights Reserved.
// SPDX-License-Identifier: Apache-2.0

// Build-time configuration of the kernels.
//   SWZ_LOG2N   log2 of the transform size N
//   SWZ_LOG2W   log2 of the number of lanes W (values per beat), 1 <= SWZ_LOG2W < SWZ_LOG2N
//   SWZ_BATCH   transforms processed back to back by one call
//   SWZ_RADIX   radix of the pipelines: 2 (default), 4, or 8. The last stage
//               takes the remaining factor when the radix does not divide N
//               evenly.
#ifndef SWZ_KERNELS_CONFIG_H_
#define SWZ_KERNELS_CONFIG_H_

#ifndef SWZ_LOG2N
#define SWZ_LOG2N 8
#endif
#ifndef SWZ_LOG2W
#define SWZ_LOG2W 3
#endif
#ifndef SWZ_BATCH
#define SWZ_BATCH 4
#endif
#ifndef SWZ_RADIX
#define SWZ_RADIX 2
#endif

enum : unsigned {
  SWZ_N = 1u << SWZ_LOG2N,
  SWZ_W = 1u << SWZ_LOG2W,
  SWZ_R = SWZ_N / SWZ_W,              // beats per transform
  SWZ_BEATS = SWZ_BATCH * SWZ_R       // beats per call
};

#endif
