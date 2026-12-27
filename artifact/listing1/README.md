# Listing 1: Stage Buffer and Caller

* **(a)** The storage and the accesses with constant bank numbers are [`StageBuffer`](../../include/swizzle/stage_buffer.h). The listing leaves out the control and the lane selection, which are in the header.
* **(b)** The caller is [`examples/stage_buffer/stage_buffer.cpp`](../../examples/stage_buffer/stage_buffer.cpp).

The script compiles the caller for the strides 4 and 8 and compares all outputs with the expected sums and differences:

```bash
sh artifact/listing1/run.sh
```

```
stride 4: 16 outputs, PASS
stride 8: 16 outputs, PASS
```

## Synthesis (optional, about 4 minutes)

With Vitis HLS in `PATH`, this synthesizes and cosimulates both strides. The loop of either design reaches II = 1:

```bash
mkdir -p artifact/listing1/out && cd artifact/listing1/out
vitis_hls -f ../../../examples/stage_buffer/run_hls.tcl | grep -E "Final II|co-simulation finished"
```

```
INFO: [HLS 200-1470] Pipelining result : Target II = 1, Final II = 1, Depth = 10, loop 'VITIS_LOOP_17_1'
INFO: [COSIM 212-1000] *** C/RTL co-simulation finished: PASS ***
INFO: [HLS 200-1470] Pipelining result : Target II = 1, Final II = 1, Depth = 11, loop 'VITIS_LOOP_17_1'
INFO: [COSIM 212-1000] *** C/RTL co-simulation finished: PASS ***
```
