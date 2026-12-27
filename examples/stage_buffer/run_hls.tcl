# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
# vitis_hls -f run_hls.tcl: C simulation, synthesis, and cosimulation of both strides.
set here [file dirname [file normalize [info script]]]
foreach top {stage_stride4 stage_stride8} {
  open_project -reset prj_$top
  set_top $top
  add_files $here/stage_buffer.cpp -cflags "-std=c++14 -I$here/../../include"
  add_files -tb $here/stage_buffer.cpp -cflags "-std=c++14 -I$here/../../include"
  open_solution -reset sol1
  set_part xcu280-fsvh2892-2L-e
  create_clock -period 3.333
  csim_design
  csynth_design
  cosim_design -rtl verilog
  close_project
}
exit
