# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
#   make -j4 quick    every check that needs no Vitis (about a minute):
#                     Fig. 1, Fig. 2, Listing 1, Theorem 1, the ablation
#                     variants, and all tables and plots from the paper data
#   make reports DATA=work|paper|rerun    all tables and plots from other data
PYTHON ?= python3
DATA ?= paper
RUN = figure1 figure2 listing1 theorem1
REPORT = table1 table2 table3 table4 figure3 figure4

.PHONY: quick variants reports $(RUN) $(REPORT)
quick: $(RUN) variants reports
	@echo "all artifact checks passed"
$(RUN):
	@sh $@/run.sh > /dev/null && echo "$@: PASS"
variants:
	@$(MAKE) --no-print-directory -C table4
reports: $(REPORT)
$(REPORT):
	@$(PYTHON) $@/report.py --data $(DATA) > /dev/null && echo "$@: report written to artifact/$@/out"
