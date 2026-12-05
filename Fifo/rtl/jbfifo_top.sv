// Simulation-only wrapper connecting external SRAM models to JbFifo.
module JbFifoTop (
  input logic clk, rstn,
  input logic [31:0] din,
  input logic din_valid, dout_ready,
  output wire din_ready, dout_valid, o_empty, o_full,
  output wire [31:0] dout
);
  wire [1:0] sram_clk, sram_we, sram_re;
  wire [15:0] sram_rd_addr, sram_wr_addr;
  wire [63:0] sram_wr_data, sram_rd_data;

  JbFifo dut (
    .clk(clk), .rstn(rstn), .din(din), .din_valid(din_valid),
    .din_ready(din_ready), .dout(dout), .dout_valid(dout_valid),
    .dout_ready(dout_ready), .o_empty(o_empty), .o_full(o_full),
    .sram_clk(sram_clk), .sram_we(sram_we), .sram_re(sram_re),
    .sram_rd_addr(sram_rd_addr), .sram_wr_addr(sram_wr_addr),
    .sram_wr_data(sram_wr_data), .sram_rd_data(sram_rd_data)
  );

  for (genvar bank = 0; bank < 2; bank++) begin : sram_bank
    JbFifoSram1Rw sram (
      .clk(sram_clk[bank]), .we(sram_we[bank]),
      .addr(sram_rd_addr[bank*8 +: 7]),
      .wr_data(sram_wr_data[bank*32 +: 32]),
      .rd_data(sram_rd_data[bank*32 +: 32])
    );
  end
endmodule
