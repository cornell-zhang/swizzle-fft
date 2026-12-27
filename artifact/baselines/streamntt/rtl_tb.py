#!/usr/bin/env python3
# Copyright SwizzleFFT authors. All Rights Reserved.
# SPDX-License-Identifier: Apache-2.0
"""RTL-level testbench generator and checker for one StreamNTT ntt_core (TAPA RTL).

Not part of StreamNTT. Reads the generated ntt.h only for the constants
(K, n, BU, MOD, psi). Subcommands:
  gen   <ntt.h> <outdir> <nrand> <stall>   write tb.sv, in_all.hex, ref.npy
  check <ntt.h> <outdir>                   compare out_all.hex with the reference
Conventions follow the repo host.cpp: input beat (t, d) = (odd, even) with
even = x[2BU*t+d], odd = x[2BU*t+BU+d]; output position j holds X[bitrev(j)],
hw[2BU*t+2d] = low half, hw[2BU*t+2d+1] = high half.
"""
import re, sys, os
import numpy as np


def parse_header(path):
    s = open(path).read()
    def c(name):
        m = re.search(r"constexpr\s+(?:int|HostData)\s+%s\s*=\s*(\d+)\s*;" % name, s)
        return int(m.group(1))
    return dict(K=c("K"), n=c("n"), BU=c("BU"), psi=c("psi"),
                q=int(re.search(r"#define MOD (\d+)", s).group(1)))


def reference(P, polys):
    n, q, psi = P["n"], P["q"], P["psi"]
    pw = [1] * (2 * n)
    for e in range(1, 2 * n):
        pw[e] = pw[e - 1] * psi % q
    assert pw[n] == q - 1, "psi is not a primitive 2n-th root"
    i = np.arange(n, dtype=np.int64)[:, None]
    k = np.arange(n, dtype=np.int64)[None, :]
    omega = np.array(pw, dtype=np.uint64)[(2 * i * k + k) % (2 * n)]
    A = np.array(polys, dtype=np.uint64).T            # n x npoly
    lo = A & np.uint64(0xFFFF)
    hi = A >> np.uint64(16)
    qq = np.uint64(q)
    r = (((omega @ hi) % qq) * np.uint64(65536) + (omega @ lo)) % qq
    return r.T                                          # npoly x n (natural order X[i])


def make_polys(P, nrand):
    n, q = P["n"], P["q"]
    rng = np.random.default_rng(2026)
    polys = [rng.integers(0, q, size=n, dtype=np.uint64) for _ in range(nrand)]
    polys.append(np.zeros(n, dtype=np.uint64))
    polys.append(np.full(n, q - 1, dtype=np.uint64))
    polys.append(np.array([(q - 1) if j & 1 else 0 for j in range(n)], dtype=np.uint64))
    a = np.zeros(n, dtype=np.uint64); a[0] = 1; polys.append(a)
    a = np.zeros(n, dtype=np.uint64); a[n - 1] = q - 1; polys.append(a)
    polys.append(np.array([(j * 7919 + 1) % q for j in range(n)], dtype=np.uint64))
    return polys


TB = r"""`timescale 1ns/1ps
module tb;
  localparam BU = @BU@;
  localparam K = @K@;
  localparam DEPTH = @DEPTH@;
  localparam NPOLY = @NPOLY@;
  localparam TOTAL = NPOLY*DEPTH;
  localparam STALL = @STALL@;
  localparam W = 2*K;
  reg clk = 0, rst_n = 0, start = 0;
  always #1.6665 clk = ~clk;

  reg [W-1:0] in_mem  [0:BU*TOTAL-1];
  reg [W-1:0] out_mem [0:BU*TOTAL-1];
  integer in_ptr [0:BU-1];
  integer out_ptr [0:BU-1];
  reg [BU-1:0] in_avail, out_avail;
  reg [31:0] lfsr = 32'hACE1_2468;

  wire [BU-1:0] in_empty_n, in_read, out_full_n, out_write;
  wire [BU*W-1:0] in_dout, out_din;
  wire ap_done, ap_idle, ap_ready;

  genvar g;
  generate for (g = 0; g < BU; g = g + 1) begin : lane
    assign in_empty_n[g] = (in_ptr[g] < TOTAL) && in_avail[g];
    assign in_dout[g*W +: W] = in_mem[g*TOTAL + in_ptr[g]];
    assign out_full_n[g] = out_avail[g];
  end endgenerate

  ntt_core dut (
    .ap_clk(clk), .ap_rst_n(rst_n), .ap_start(start),
    .ap_done(ap_done), .ap_idle(ap_idle), .ap_ready(ap_ready)
@PORTS@
  );

  integer cyc = 0, started = 0, d, p;
  integer first_in [0:NPOLY-1];
  integer last_in [0:NPOLY-1];
  integer first_out [0:NPOLY-1];
  integer last_out [0:NPOLY-1];
  reg done_flag;

  // Random availability / backpressure (changes at negedge, stable at posedge).
  always @(negedge clk) begin
    lfsr <= {lfsr[30:0], lfsr[31] ^ lfsr[21] ^ lfsr[1] ^ lfsr[0]};
    if (STALL == 0) begin in_avail <= {BU{1'b1}}; out_avail <= {BU{1'b1}}; end
    else begin
      for (d = 0; d < BU; d = d + 1) begin
        in_avail[d]  <= (lfsr[(2*d) % 28 +: 2] != 2'b00);       // ~75 percent
        out_avail[d] <= (lfsr[(2*d+7) % 28 +: 2] != 2'b00);     // ~75 percent
      end
    end
  end

  initial begin
    $readmemh("in_all.hex", in_mem);
    for (d = 0; d < BU; d = d + 1) begin in_ptr[d] = 0; out_ptr[d] = 0; end
    for (p = 0; p < NPOLY; p = p + 1) begin first_in[p] = -1; last_in[p] = -1; first_out[p] = -1; last_out[p] = -1; end
    in_avail = {BU{1'b1}}; out_avail = {BU{1'b1}};
    done_flag = 0;
    repeat (10) @(posedge clk);
    rst_n = 1;
    repeat (5) @(posedge clk);
    start = 1;
    @(posedge clk);
    start = 0;
  end

  always @(posedge clk) if (rst_n) begin
    cyc <= cyc + 1;
    for (d = 0; d < BU; d = d + 1) begin
      if (in_read[d] && in_empty_n[d]) begin
        if (d == 0) begin
          if (in_ptr[0] % DEPTH == 0) first_in[in_ptr[0] / DEPTH] = cyc;
          if (in_ptr[0] % DEPTH == DEPTH-1) last_in[in_ptr[0] / DEPTH] = cyc;
        end
        in_ptr[d] <= in_ptr[d] + 1;
      end
      if (out_write[d] && out_full_n[d]) begin
        out_mem[d*TOTAL + out_ptr[d]] <= out_din[d*W +: W];
        if (d == 0) begin
          if (out_ptr[0] % DEPTH == 0) first_out[out_ptr[0] / DEPTH] = cyc;
          if (out_ptr[0] % DEPTH == DEPTH-1) last_out[out_ptr[0] / DEPTH] = cyc;
        end
        out_ptr[d] <= out_ptr[d] + 1;
      end
    end
    if (!done_flag) begin
      done_flag = 1;
      for (d = 0; d < BU; d = d + 1) if (out_ptr[d] < TOTAL) done_flag = 0;
      if (done_flag) begin
        repeat (3) @(posedge clk);
        for (p = 0; p < NPOLY; p = p + 1)
          $display("STAT poly %0d first_in %0d last_in %0d first_out %0d last_out %0d", p, first_in[p], last_in[p], first_out[p], last_out[p]);
        $writememh("out_all.hex", out_mem);
        $display("SIMDONE cycles=%0d", cyc);
        $finish;
      end
    end
    if (cyc > @TIMEOUT@) begin
      $display("TIMEOUT cycles=%0d out_ptr0=%0d in_ptr0=%0d", cyc, out_ptr[0], in_ptr[0]);
      $finish;
    end
  end
endmodule
"""


def ports(BU):
    L = []
    for i in range(BU):
        L.append(f"    ,.core_istreams_{i}_dout(in_dout[{i}*W +: W]), .core_istreams_{i}_dout_eot(1'b0)"
                 f", .core_istreams_{i}_empty_n(in_empty_n[{i}]), .core_istreams_{i}_read(in_read[{i}])")
        L.append(f"    ,.core_istreams_peek_{i}_dout(in_dout[{i}*W +: W]), .core_istreams_peek_{i}_dout_eot(1'b0)"
                 f", .core_istreams_peek_{i}_empty_n(in_empty_n[{i}]), .core_istreams_peek_{i}_read()")
        L.append(f"    ,.core_ostreams_{i}_din(out_din[{i}*W +: W]), .core_ostreams_{i}_din_eot()"
                 f", .core_ostreams_{i}_full_n(out_full_n[{i}]), .core_ostreams_{i}_write(out_write[{i}])")
        L.append(f"    ,.core_ostreams_peek_{i}({{1'b0, in_dout[{i}*W +: W]}})")
    return "\n".join(L)


def bitrev(i, bits):
    return int(format(i, "0%db" % bits)[::-1], 2)


def main():
    cmd, hdr, outdir = sys.argv[1], sys.argv[2], sys.argv[3]
    P = parse_header(hdr)
    n, BU, K, q = P["n"], P["BU"], P["K"], P["q"]
    DEPTH = n // (2 * BU)
    logN = n.bit_length() - 1
    os.makedirs(outdir, exist_ok=True)
    if cmd == "gen":
        nrand, stall = int(sys.argv[4]), int(sys.argv[5])
        polys = make_polys(P, nrand)
        npoly = len(polys)
        ref = reference(P, polys)
        np.save(os.path.join(outdir, "ref.npy"), ref)
        total = npoly * DEPTH
        lines = [None] * (BU * total)
        for p, a in enumerate(polys):
            a = [int(x) for x in a]
            for t in range(DEPTH):
                for d in range(BU):
                    even = a[2 * BU * t + d]
                    odd = a[2 * BU * t + BU + d]
                    lines[d * total + p * DEPTH + t] = "%x" % ((odd << K) | even)
        open(os.path.join(outdir, "in_all.hex"), "w").write("\n".join(lines) + "\n")
        tb = (TB.replace("@BU@", str(BU)).replace("@K@", str(K)).replace("@DEPTH@", str(DEPTH))
              .replace("@NPOLY@", str(npoly)).replace("@STALL@", str(stall))
              .replace("@PORTS@", ports(BU)).replace("@TIMEOUT@", str(60 * total + 20000)))
        open(os.path.join(outdir, "tb.sv"), "w").write(tb)
        print(f"generated: n={n} q={q} BU={BU} K={K} DEPTH={DEPTH} npoly={npoly} stall={stall}")
    elif cmd == "check":
        ref = np.load(os.path.join(outdir, "ref.npy"))
        npoly = ref.shape[0]
        total = npoly * DEPTH
        raw = open(os.path.join(outdir, "out_all.hex")).read().split()
        raw = [r for r in raw if not r.startswith("//") and not r.startswith("@")]
        assert len(raw) == BU * total, (len(raw), BU * total)
        mask = (1 << K) - 1
        errs = 0
        for p in range(npoly):
            hw = [0] * n
            for t in range(DEPTH):
                for d in range(BU):
                    s = raw[d * total + p * DEPTH + t]
                    if "x" in s.lower():
                        errs += 1
                        continue
                    v = int(s, 16)
                    hw[2 * BU * t + 2 * d] = v & mask
                    hw[2 * BU * t + 2 * d + 1] = (v >> K) & mask
            for j in range(n):
                if hw[j] != int(ref[p][bitrev(j, logN)]):
                    errs += 1
                    if errs < 10:
                        print(f"MISMATCH poly {p} hw_idx {j} got {hw[j]} exp {int(ref[p][bitrev(j, logN)])}")
        print(("FAILED %d mismatches" % errs) if errs else f"RTL PASSED ({npoly} polynomials x {n} coefficients)")
        sys.exit(1 if errs else 0)


main()
