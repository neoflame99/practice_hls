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
  logic [31:0] result [2];
  logic read_bank;

  always_ff @(posedge clk or negedge rstn) begin
    if (!rstn)
      read_bank <= 0;
    else if (read_enable)
      read_bank <= rptr[0];
  end
  assign ram_result = result[read_bank];
  assign bank_conflict = rptr[0] == wptr[0];

  for (genvar bank = 0; bank < 2; bank++) begin : bank_instance
    wire write_bank = write_enable && wptr[0] == 1'(bank);
    wire read_this_bank = read_enable && rptr[0] == 1'(bank);
    wire [6:0] address = write_bank ? wptr[7:1] : rptr[7:1];
    wire [6:0] mem_addr;
    wire [31:0] mem_wr_data, mem_rd_data;
    wire mem_we, mem_re;
    wire command_ready, result_valid;

    JbFifoRam1RwPorts ports (
      .clk(clk), .rstn(rstn), .command({address, write_word, write_bank, read_this_bank}),
      .command_vld(rstn), .command_rdy(command_ready),
      .data(result[bank]), .data_vld(result_valid), .data_rdy(1'b1),
      .mem_addr(mem_addr), .mem_wr_data(mem_wr_data), .mem_rd_data(mem_rd_data),
      .mem_we(mem_we), .mem_re(mem_re)
    );
    JbFifoSramClockGate clock_gate (
      .clk(clk), .we(mem_we), .re(mem_re), .sram_clk(sram_clk[bank])
    );
    assign sram_rd_addr[bank*8 +: 8] = {1'b0, mem_addr};
    assign sram_wr_addr[bank*8 +: 8] = {1'b0, mem_addr};
    assign sram_wr_data[bank*32 +: 32] = mem_wr_data;
    assign sram_we[bank] = mem_we;
    assign sram_re[bank] = mem_re;
    assign mem_rd_data = sram_rd_data[bank*32 +: 32];

`ifndef SYNTHESIS
    assert property (@(posedge clk) disable iff (!rstn) !(mem_we && mem_re));
    assert property (@(posedge clk) disable iff (!rstn) command_ready);
    assert property (@(posedge clk) disable iff (!rstn)
                     (read_pending && read_bank == 1'(bank)) |-> result_valid);
`endif
  end

endmodule
