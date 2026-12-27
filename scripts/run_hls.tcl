# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
#
# Vitis HLS flow for the kernels in kernels/: C simulation, synthesis, and
# optional RTL cosimulation. All settings are environment variables:
#
#   KERNEL=fft_stream LOG2N=8 LOG2W=3 BATCH=32 COSIM=1 vitis_hls -f scripts/run_hls.tcl
#
#   KERNEL     fft_banked | fft_stream | fht_banked | fht_stream | fht_iter |
#              ntt_banked | ntt_stream
#   LOG2N      log2 of the transform size N
#   LOG2W      log2 of the number of lanes W (values per cycle)
#   BATCH      transforms that one call processes back to back
#   RADIX      2 (default), 4, or 8, for fft_banked, fht_banked, and fft_stream
#   NATURAL    1: natural-order output of fft_stream (required for radix 4 and 8)
#   Q          modulus of the ntt kernels
#   NORMALIZE  1: divide the fht outputs by sqrt(N)
#   ADDSUB     dsp: DSP-based floating-point adders (default: LUTs)
#   FMUL       floating-point multiplier: fulldsp (2 DSPs) or the default maxdsp (3 DSPs)
#   STYLE      loop pipeline style: flp (default), frp, or stp
#   CLOCK      clock period in ns (default 3.333)
#   PART       device (default xcu280-fsvh2892-2L-e)
#   COSIM      1: RTL cosimulation with a port-level trace
#   PRJ        project directory (default prj_<kernel>_n<LOG2N>_w<LOG2W>)
#   SRC        top-level source file (default kernels/<KERNEL>.cpp)
#   EXTRA_CFLAGS  additional compiler flags for the design and the testbench
proc env_or {name default} {
  if {[info exists ::env($name)] && $::env($name) ne ""} { return $::env($name) }
  return $default
}
set root      [file dirname [file dirname [file normalize [info script]]]]
set kernel    [env_or KERNEL fft_stream]
set log2n     [env_or LOG2N 8]
set log2w     [env_or LOG2W 3]
set batch     [env_or BATCH 32]
set radix     [env_or RADIX 2]
set natural   [env_or NATURAL 0]
set q         [env_or Q ""]
set normalize [env_or NORMALIZE 0]
set addsub    [env_or ADDSUB ""]
set fmul      [env_or FMUL ""]
set style     [env_or STYLE ""]
set clock     [env_or CLOCK 3.333]
set part      [env_or PART xcu280-fsvh2892-2L-e]
set cosim     [env_or COSIM 0]
set prj       [env_or PRJ prj_${kernel}_n${log2n}_w${log2w}]
set src       [env_or SRC $root/kernels/$kernel.cpp]
set extra     [env_or EXTRA_CFLAGS ""]

set cflags "-std=c++14 -I$root/include -I$root/kernels"
append cflags " -DSWZ_LOG2N=$log2n -DSWZ_LOG2W=$log2w -DSWZ_BATCH=$batch"
if {$radix != 2}      { append cflags " -DSWZ_RADIX=$radix" }
if {$natural}         { append cflags " -DSWZ_NATURAL_ORDER" }
if {$q ne ""}         { append cflags " -DSWZ_Q=${q}ULL" }
if {$normalize}       { append cflags " -DSWZ_FHT_NORMALIZE" }
if {$addsub eq "dsp"} { append cflags " -DSWIZZLE_DSP_ADDSUB" }
if {$fmul ne ""}      { append cflags " -DSWIZZLE_FMUL_IMPL=$fmul" }
if {$style ne ""}     { append cflags " -DSWIZZLE_PIPELINE_STYLE=$style" }
if {$extra ne ""}     { append cflags " $extra" }
set tb "tb_[lindex [split $kernel _] 0]"
set tbflags $cflags
if {[string match *_stream $kernel]} { append tbflags " -DSWZ_STREAM" }
if {[string match *_iter $kernel]}   { append tbflags " -DSWZ_ITER" }

open_project -reset $prj
set_top $kernel
add_files $src -cflags $cflags
add_files -tb $root/tests/$tb.cpp -cflags $tbflags
open_solution -reset sol1 -flow_target vivado
set_part $part
create_clock -period $clock -name default
csim_design
csynth_design
if {$cosim} { cosim_design -trace_level port -rtl verilog }
exit
