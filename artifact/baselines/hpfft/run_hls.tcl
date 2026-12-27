# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
# Vitis HLS flow of the HP-FFT baseline, run in a directory with FFT.cpp, FFT.h,
# and testbench.cpp. Same settings as HP-FFT's common.tcl (including
# -unsafe_math_optimizations), at the part and clock of the paper.
#
# The cosimulation is only set up here (-setup). The top function of HP-FFT never
# raises ap_done for the last transform under 2023.2, because its dataflow
# processes restart by themselves, so a plain cosim_design does not terminate.
# scripts/flows.py runs the simulation with a bound and reads the handshakes.
open_project -reset build
add_files "FFT.cpp testbench.cpp"
open_solution -reset FFT_300MHz
set_part xcu280-fsvh2892-2L-e
set_top FFT_TOP
create_clock -period 3.333
config_compile -unsafe_math_optimizations
add_files -tb testbench.cpp
csim_design
csynth_design
cosim_design -setup -trace_level port -rtl verilog
exit
