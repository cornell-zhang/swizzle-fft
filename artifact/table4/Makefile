# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
# make -j8: functional checks of the ablation variants with a C++14 compiler.
CXX ?= c++
ROOT = ../..
CXXFLAGS = -std=c++14 -O1 -Wall -Wextra -Wno-unknown-pragmas -I. -I$(ROOT)/tests/sim \
           -I$(ROOT)/include -I$(ROOT)/kernels
VARIANTS = nooverlap runtimewrite cyclic
# <log2 N>_<log2 W>
SIZES = 2_1 4_1 4_2 6_2 6_5 8_3 10_2 10_4 10_6
CHECKS = $(foreach v,$(VARIANTS),$(foreach s,$(SIZES),$(v)_$(s)))
part = $(word $(1),$(subst _, ,$@))

.PHONY: all $(CHECKS)
all: $(CHECKS)
$(CHECKS):
	@mkdir -p build
	@$(CXX) $(CXXFLAGS) -DSWZ_ABLATION=$(call part,1) -DSWZ_LOG2N=$(call part,2) -DSWZ_LOG2W=$(call part,3) \
	    fft_banked_ablation.cpp $(ROOT)/tests/tb_fft.cpp -o build/$@
	@out=$$(build/$@); rc=$$?; printf '%-20s %s\n' '$@' "$$out"; exit $$rc
