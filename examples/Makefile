# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
# make -j2: functional simulation of the examples with a C++14 compiler.
CXX ?= c++
CXXFLAGS = -std=c++14 -O1 -Wall -Wextra -Wno-unknown-pragmas -I../tests/sim -I../include
EXAMPLES = stage_buffer fft1024

.PHONY: all $(EXAMPLES)
all: $(EXAMPLES)
$(EXAMPLES):
	@mkdir -p build
	@$(CXX) $(CXXFLAGS) $@/$@.cpp -o build/$@
	@build/$@
