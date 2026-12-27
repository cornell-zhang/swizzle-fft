# Copyright SwizzleFFT authors.
# SPDX-License-Identifier: MIT
#
# Functional checks of all kernels with a plain C++14 compiler. No Vitis is
# needed: sim/ holds stand-ins for hls_stream.h and ap_int.h.
#
#   make -j8             all checks
#   make -j8 fft-stream  one group (see GROUPS)
#
# Every check is its own target, so -j runs them in parallel. A check compiles
# one kernel for one (N, W) and compares two calls with a reference model.

CXX ?= c++
CXXFLAGS = -std=c++14 -O1 -Wall -Wextra -Wno-unknown-pragmas -Isim -I../include -I../kernels

GROUPS = layout plans fft-banked fft-stream fft-radix fht ntt

# Sizes are <log2 N>,<log2 W>.
FFT_BANKED  = 2,1 3,2 4,1 4,2 4,3 6,1 6,3 6,4 6,5 8,1 8,2 8,3 8,4 8,5 8,6 8,7 10,4 10,5 10,6 12,4
FFT_STREAM  = 2,1 3,2 4,1 4,3 6,1 6,3 8,1 8,2 8,3 8,4 8,5 8,6 10,4 10,6 12,4
FFT_NATURAL = 2,1 3,2 4,2 4,3 6,3 6,4 6,5 8,1 8,2 8,3 8,4 8,5 8,6 8,7 10,5 10,6
# A banked radix-2^K stage needs K <= log2 W <= log2 N - K, a streaming one K <= log2 W.
BANKED_R4   = 4,2 5,2 5,3 6,2 6,3 6,4 8,2 8,3 8,4 8,5 8,6 9,3 10,2 10,4 10,6 10,8
BANKED_R8   = 6,3 7,3 7,4 8,3 8,4 8,5 9,3 9,6 10,3 10,5 10,6 10,7 12,4
STREAM_R4   = 4,2 4,3 5,2 6,2 6,3 6,5 8,3 8,4 8,6 10,2 10,3 10,4 10,5 10,6 12,5
STREAM_R8   = 6,3 7,3 7,4 8,3 8,5 9,3 10,3 10,4 10,5 10,6 12,4
STREAM_PLAN = 4,2 6,3 10,4
FHT_SIZES   = 2,1 4,1 4,3 6,2 8,3 8,4 10,5 13,4 13,5
FHT_R4      = 4,2 6,3 8,3 10,5
FHT_R8      = 6,3 8,3 9,4 10,5
FHT_ITER    = 3,1 4,1 4,2 6,2 6,4 8,3 8,4 10,5 13,3 13,4 13,5
NTT_SIZES   = 4,1 4,3 6,2 8,1 8,3 8,4 8,5 10,2 10,3 10,4
NTT_Q       = 8380417 12289 3221225473
# 7681 supports N <= 256 only (2N must divide Q - 1).
NTT_7681    = 4,1 4,3 6,2 8,1 8,4 8,5

.PHONY: all $(GROUPS) clean
all: $(GROUPS)
	@echo "all functional checks passed"

comma := ,
n = $(word 1,$(subst $(comma), ,$(1)))
w = $(word 2,$(subst $(comma), ,$(1)))

build:
	@mkdir -p build

# $(call check,<group>,<name>,<sizes>,<kernel>,<testbench>,<flags>)
check = $(foreach c,$(3),$(eval $(call rule,$(1),$(2)-n$(call n,$(c))-w$(call w,$(c)),$(call n,$(c)),$(call w,$(c)),$(4),$(5),$(6))))
define rule
.PHONY: $(2)
$(1): $(2)
$(2): | build
	@$$(CXX) $$(CXXFLAGS) -DSWZ_LOG2N=$(3) -DSWZ_LOG2W=$(4) $(7) ../kernels/$(5).cpp $(6).cpp -o build/$(2)
	@out=$$$$(build/$(2)); rc=$$$$?; printf '%-30s %s\n' '$(2)' "$$$$out"; exit $$$$rc
endef

NATURAL = -DSWZ_STREAM -DSWZ_NATURAL_ORDER
NORM    = -DSWZ_FHT_NORMALIZE -DSWZ_TB_LANE_MAJOR

$(call check,fft-banked,fft-banked,$(FFT_BANKED),fft_banked,tb_fft,)
$(call check,fft-stream,fft-stream,$(FFT_STREAM),fft_stream,tb_fft,-DSWZ_STREAM)
$(call check,fft-stream,fft-stream-nat,$(FFT_NATURAL),fft_stream,tb_fft,$(NATURAL))
$(call check,fft-radix,fft-banked-r4,$(BANKED_R4),fft_banked,tb_fft,-DSWZ_RADIX=4)
$(call check,fft-radix,fft-banked-r8,$(BANKED_R8),fft_banked,tb_fft,-DSWZ_RADIX=8)
$(call check,fft-radix,fft-stream-r4,$(STREAM_R4),fft_stream,tb_fft,$(NATURAL) -DSWZ_RADIX=4)
$(call check,fft-radix,fft-stream-r8,$(STREAM_R8),fft_stream,tb_fft,$(NATURAL) -DSWZ_RADIX=8)
$(call check,fft-radix,fft-stream-plan2,$(STREAM_PLAN),fft_stream,tb_fft,$(NATURAL) -DSWZ_STREAM_PLAN)
$(call check,fht,fht-banked,$(FHT_SIZES),fht_banked,tb_fht,)
$(call check,fht,fht-banked-lane,$(FHT_SIZES),fht_banked,tb_fht,-DSWZ_TB_LANE_MAJOR)
$(call check,fht,fht-banked-norm,$(FHT_SIZES),fht_banked,tb_fht,$(NORM))
$(call check,fht,fht-banked-r4,$(FHT_R4),fht_banked,tb_fht,-DSWZ_RADIX=4)
$(call check,fht,fht-banked-r8,$(FHT_R8),fht_banked,tb_fht,-DSWZ_RADIX=8 -DSWZ_TB_LANE_MAJOR)
$(call check,fht,fht-stream,$(FHT_SIZES),fht_stream,tb_fht,-DSWZ_STREAM)
$(call check,fht,fht-stream-lane,$(FHT_SIZES),fht_stream,tb_fht,-DSWZ_STREAM -DSWZ_TB_LANE_MAJOR)
$(call check,fht,fht-stream-norm,$(FHT_SIZES),fht_stream,tb_fht,-DSWZ_STREAM $(NORM))
$(call check,fht,fht-iter,$(FHT_ITER),fht_iter,tb_fht,-DSWZ_ITER)
$(call check,fht,fht-iter-norm,$(FHT_ITER),fht_iter,tb_fht,-DSWZ_ITER $(NORM))
$(call check,fht,fht-iter-dsp,$(FHT_ITER),fht_iter,tb_fht,-DSWZ_ITER -DSWIZZLE_DSP_ADDSUB)
$(foreach q,$(NTT_Q),$(call check,ntt,ntt-banked-q$(q),$(NTT_SIZES),ntt_banked,tb_ntt,-DSWZ_Q=$(q)ULL))
$(foreach q,$(NTT_Q),$(call check,ntt,ntt-stream-q$(q),$(NTT_SIZES),ntt_stream,tb_ntt,-DSWZ_STREAM -DSWZ_Q=$(q)ULL))
$(call check,ntt,ntt-banked-q7681,$(NTT_7681),ntt_banked,tb_ntt,-DSWZ_Q=7681ULL)
$(call check,ntt,ntt-stream-q7681,$(NTT_7681),ntt_stream,tb_ntt,-DSWZ_STREAM -DSWZ_Q=7681ULL)

# The compile-time layout contracts, including that a cyclic map is rejected.
layout: | build
	@$(CXX) $(CXXFLAGS) test_layout.cpp -o build/test_layout && build/test_layout
	@if $(CXX) $(CXXFLAGS) -DEXPECT_REJECTED -fsyntax-only test_layout.cpp 2> build/rejected.log; then \
	  echo "FAIL: a conflicting layout compiled"; exit 1; \
	else grep -q "layout conflicts on the butterfly reads" build/rejected.log && \
	  echo "layout: a conflicting layout is a compile error"; fi

# Mixed radix plans, the streaming Hadamard transform in radix 4 and 8, and the
# two settings that must not compile: an unsupported modulus and an unsupported radix.
plans: | build
	@$(CXX) $(CXXFLAGS) test_plans.cpp -o build/test_plans && build/test_plans
	@if $(CXX) $(CXXFLAGS) -DEXPECT_REJECTED -fsyntax-only test_plans.cpp 2> build/rejected_q.log; then \
	  echo "FAIL: an unsupported modulus compiled"; exit 1; \
	else grep -q "the reduction needs a modulus" build/rejected_q.log && \
	  echo "plans: an unsupported modulus is a compile error"; fi
	@for k in fht_stream fht_iter ntt_banked ntt_stream; do \
	  if $(CXX) $(CXXFLAGS) -DSWZ_RADIX=4 -fsyntax-only ../kernels/$$k.cpp 2> build/rejected_$$k.log; then \
	    echo "FAIL: $$k accepted radix 4"; exit 1; \
	  else grep -q "supports radix 2 only" build/rejected_$$k.log || exit 1; fi; done; \
	  echo "plans: an unsupported radix is a compile error"

clean:
	rm -rf build
