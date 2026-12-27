# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
# Vitis HLS flow for the extracted FlexLLM FHT kernels.
#   KERNEL=dec|pref LOG2N=13 PAR=16 CLOCK=3.333 COSIM=0|1 vitis_hls -f run_hls.tcl
# Run ./fetch.sh first. Defaults follow FlexLLM's U280 decode configuration.
# TRANSFORMS sets the number of transforms the testbench runs. SCALE overrides
# the output divisor (FlexLLM: sqrt(N); 1.0 removes the normalization).
proc env_or {name default} {
  if {[info exists ::env($name)]} { return $::env($name) }
  return $default
}
set kernel [env_or KERNEL dec]
set log2n  [env_or LOG2N 13]
set par    [env_or PAR [expr {$kernel eq "pref" ? 8 : 16}]]
set clock  [env_or CLOCK 3.333]
set part   [env_or PART xcu280-fsvh2892-2L-e]
set cosim  [env_or COSIM 0]
set transforms [env_or TRANSFORMS ""]
set scale  [env_or SCALE ""]
set prj    [env_or PRJ prj_${kernel}_n${log2n}_p${par}]

set here   [file dirname [file normalize [info script]]]
set cflags "-I$here/shim -I$here/upstream -DFHT_LOG2N=$log2n -DFHT_PAR=$par"
if {$scale ne ""} { append cflags " -DFHT_SCALE=$scale" }
set tbflags $cflags
if {$kernel eq "pref"} { append tbflags " -DFHT_TB_PREF" }
if {$transforms ne ""} { append tbflags " -DTB_TRANSFORMS=$transforms" }

open_project -reset $prj
set_top flexllm_${kernel}_fht
add_files $here/fht_top.cpp -cflags $cflags
add_files -tb $here/tb.cpp -cflags $tbflags
open_solution -reset sol1 -flow_target vivado
set_part $part
create_clock -period $clock -name default
csim_design
csynth_design
if {$cosim} { cosim_design -trace_level port -rtl verilog }
exit
