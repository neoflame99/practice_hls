module JbFifoMemory (
  input  logic        clk, rstn,
  input  logic [7:0]  rptr, wptr,
  input  logic        read_enable, write_enable, read_pending,
  input  logic [31:0] write_word,
  output wire         bank_conflict,
  output wire [31:0]  ram_result,
  output wire [1:0]  sram_clk, sram_we, sram_re,
  output wire [15:0] sram_rd_addr, sram_wr_addr,
  output wire [63:0] sram_wr_data,
  input  wire [63:0] sram_rd_data
);
  wire [7:0] mem_rd_addr, mem_wr_addr;
  wire [31:0] mem_rd_data, mem_wr_data;
  wire mem_rd_en, mem_wr_en;
  wire command_ready, result_valid;

  assign bank_conflict = 1'b0;

  JbFifoRam1R1WPorts ports (
    .clk(clk), .rstn(rstn),
    .command({rptr, wptr, write_word, write_enable, read_enable}),
    .command_vld(rstn), .command_rdy(command_ready),
    .data(ram_result), .data_vld(result_valid), .data_rdy(1'b1),
    .mem_rd_addr(mem_rd_addr), .mem_rd_data(mem_rd_data), .mem_rd_en(mem_rd_en),
    .mem_wr_addr(mem_wr_addr), .mem_wr_data(mem_wr_data), .mem_wr_en(mem_wr_en)
  );
  JbFifoSramClockGate clock_gate (
    .clk(clk), .we(mem_wr_en), .re(mem_rd_en), .sram_clk(sram_clk[0])
  );
  assign sram_clk[1] = 1'b0;
  assign sram_we = {1'b0, mem_wr_en};
  assign sram_re = {1'b0, mem_rd_en};
  assign sram_rd_addr = {8'b0, mem_rd_addr};
  assign sram_wr_addr = {8'b0, mem_wr_addr};
  assign sram_wr_data = {32'b0, mem_wr_data};
  assign mem_rd_data = sram_rd_data[31:0];


`ifndef SYNTHESIS
  assert property (@(posedge clk) disable iff (!rstn) command_ready);
  assert property (@(posedge clk) disable iff (!rstn) read_pending |-> result_valid);
  assert property (@(posedge clk) disable iff (!rstn)
                   (mem_rd_en && mem_wr_en) |-> mem_rd_addr != mem_wr_addr);
`endif
endmodule
