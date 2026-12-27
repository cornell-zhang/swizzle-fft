#!/usr/bin/env python3
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""Testbench and stimulus for a Spiral DFT core (module dft_top).

usage: make_tb.py <N> <W> <transforms> <out dir>

Writes tb_spiral.v and stim.hex. The testbench streams <transforms> random
transforms back to back (one every N/W cycles, the core's gap), records the
output words in out.hex, and prints one line per transform:

  STAT <k> first_in <c> first_out <c> last_out <c>

Cycles are rising clock edges. An input beat counts at the edge where the core
samples it, an output beat at the edge after the cycle in which the core
presents it, which is where a consumer would sample it.
"""
import random
import struct
import sys


def main():
    n, w, nt, out = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
    r = n // w
    rng = random.Random(1)
    with open(out + "/stim.hex", "w") as f:
        for _ in range(2 * n * nt):                      # re, im of every sample
            v = struct.unpack("<I", struct.pack("<f", rng.uniform(-1.0, 1.0)))[0]
            f.write("%08x\n" % v)
    ports = ", ".join(".X%d(x[%d]), .Y%d(y[%d])" % (i, i, i, i) for i in range(2 * w))
    tb = """`timescale 1ns/1ps
module tb_spiral;
  localparam N = %(n)d, W = %(w)d, R = %(r)d, NT = %(nt)d;
  reg clk = 0, reset = 0, next = 0;
  wire next_out;
  reg [31:0] stim [0:2*N*NT-1];
  reg [31:0] x [0:2*W-1];
  wire [31:0] y [0:2*W-1];
  dft_top dut(.clk(clk), .reset(reset), .next(next), .next_out(next_out), %(ports)s);

  always #1.6665 clk = ~clk;
  integer cycle = 0;
  always @(posedge clk) cycle <= cycle + 1;

  integer first_in [0:NT-1];
  integer t, b, i, fo;
  initial begin
    $readmemh("stim.hex", stim);
    fo = $fopen("out.hex", "w");
    for (i = 0; i < 2*W; i = i + 1) x[i] = 0;
    @(posedge clk); reset <= 1;
    @(posedge clk); reset <= 0;
    @(posedge clk); @(posedge clk);
    next <= 1;                                   // the first vector starts on the following cycle
    @(posedge clk);
    for (t = 0; t < NT; t = t + 1) begin
      for (b = 0; b < R; b = b + 1) begin
        for (i = 0; i < 2*W; i = i + 1) x[i] <= stim[(t*N + b*W)*2 + i];
        next <= (b == R-1 && t < NT-1);          // announce the next vector with the last beat
        if (b == 0) first_in[t] = cycle + 1;     // edge at which the core samples this beat
        @(posedge clk);
      end
    end
    next <= 0;
    for (i = 0; i < 2*W; i = i + 1) x[i] <= 0;
  end

  reg cap = 0;
  integer ob = 0, ot = 0, fo_cycle = 0, j;
  always @(posedge clk) begin
    if (cap) begin
      for (j = 0; j < 2*W; j = j + 1) $fwrite(fo, "%%08x\\n", y[j]);
      if (ob == 0) fo_cycle = cycle;
      if (ob == R-1) begin
        $display("STAT %%0d first_in %%0d first_out %%0d last_out %%0d", ot, first_in[ot], fo_cycle, cycle);
        ot = ot + 1;
        ob = 0;
        cap <= next_out;
        if (ot == NT) begin $fclose(fo); $finish; end
      end else ob = ob + 1;
    end else if (next_out) cap <= 1;
  end

  initial begin #%(limit)d; $display("TIMEOUT"); $finish; end
endmodule
""" % {"n": n, "w": w, "r": r, "nt": nt, "ports": ports,
       "limit": int(3.333 * (r * nt + 4 * n + 4000)) + 1000}
    with open(out + "/tb_spiral.v", "w") as f:
        f.write(tb)


if __name__ == "__main__":
    main()
