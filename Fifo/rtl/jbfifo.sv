// W=32, D=256. The status flags count SRAM words only.
module JbFifo (
  input  logic        clk,
  input  logic        rstn,
  input  logic [31:0] din,
  input  logic        din_valid,
  output logic        din_ready,
  output logic [31:0] dout,
  output logic        dout_valid,
  input  logic        dout_ready,
  output logic        o_empty,
  output logic        o_full,
  output wire [1:0]  sram_clk, sram_we, sram_re,
  output wire [15:0] sram_rd_addr, sram_wr_addr,
  output wire [63:0] sram_wr_data,
  input  wire [63:0] sram_rd_data
);
  logic [8:0] count, count_next;
  logic [7:0] rptr, rptr_next, wptr, wptr_next;
  logic input_pending, input_pending_next, input_ready;
  logic [31:0] input_word, write_word;
  logic read_enable, write_enable, bank_conflict;
  logic read_pending, output_held;
  logic [31:0] ram_result, held_word;
  logic started;

  assign din_ready = rstn && input_ready;
  assign dout_valid = rstn && (read_pending || output_held);
  assign dout = output_held ? held_word : ram_result;
  assign write_word = input_pending ? input_word : din;
  assign o_empty = started && count == 0;
  assign o_full = count == 9'd256;

  JbFifoControl control (
    .count(count), .rptr(rptr), .wptr(wptr), .input_pending(input_pending),
    .input_valid(din_valid), .output_valid(dout_valid), .output_ready(dout_ready),
    .bank_conflict(bank_conflict),
    .out({count_next, rptr_next, wptr_next, input_pending_next,
          input_ready, write_enable, read_enable})
  );

  always_ff @(posedge clk or negedge rstn) begin
    if (!rstn) begin
      count <= 0;
      rptr <= 0;
      wptr <= 0;
      input_pending <= 0;
      input_word <= 0;
      read_pending <= 0;
      output_held <= 0;
      held_word <= 0;
      started <= 0;
    end else begin
      count <= count_next;
      rptr <= rptr_next;
      wptr <= wptr_next;
      input_pending <= input_pending_next;
      if (din_ready && din_valid && !write_enable)
        input_word <= din;

      // A synchronous SRAM read supplies the next cycle's output. Capture it
      // only when the consumer stalls; the memory request path is always ready.
      read_pending <= read_enable;
      output_held <= dout_valid && !dout_ready;
      if (read_pending && !dout_ready)
        held_word <= ram_result;
      started <= 1;
    end
  end

  JbFifoMemory memory (
    .clk(clk), .rstn(rstn), .rptr(rptr), .wptr(wptr),
    .read_enable(read_enable), .write_enable(write_enable),
    .read_pending(read_pending), .write_word(write_word),
    .bank_conflict(bank_conflict), .ram_result(ram_result),
    .sram_clk(sram_clk), .sram_we(sram_we), .sram_re(sram_re),
    .sram_rd_addr(sram_rd_addr), .sram_wr_addr(sram_wr_addr),
    .sram_wr_data(sram_wr_data), .sram_rd_data(sram_rd_data)
  );

`ifndef SYNTHESIS
  assert property (@(posedge clk) disable iff (!rstn)
                   (dout_valid && !dout_ready) |=> dout_valid && $stable(dout));
`endif
endmodule
