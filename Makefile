# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
#   make -j8 test       functional checks of the library, kernels, and examples
#   make -j8 artifact   checks of the paper artifact that need no Vitis
#
# Synthesis: scripts/run_hls.tcl. Paper results: artifact/README.md.
.PHONY: test artifact clean
test:
	@$(MAKE) --no-print-directory -C tests
	@$(MAKE) --no-print-directory -C examples

artifact:
	@$(MAKE) --no-print-directory -C artifact quick

clean:
	@$(MAKE) --no-print-directory -C tests clean
	rm -rf examples/build artifact/build artifact/table4/build
