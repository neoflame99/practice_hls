// Verification top used to generate the Verilator SystemC model.
/* verilator coverage_off */
module asyncfifo_top (
  input  wire        wclk,
  input  wire        wrstn,
  input  wire        rclk,
  input  wire        rrstn,
  input  wire [31:0] din,
  input  wire        din_valid,
  output wire        din_ready,
  output wire [31:0] dout,
  output wire        dout_valid,
  input  wire        dout_ready,
  output wire        o_full,
  output wire        o_empty
);
  AsyncFifo #(.W(32)) u_fifo (
    .wclk(wclk),
    .wrstn(wrstn),
    .rclk(rclk),
    .rrstn(rrstn),
    .din(din),
    .din_valid(din_valid),
    .din_ready(din_ready),
    .dout(dout),
    .dout_valid(dout_valid),
    .dout_ready(dout_ready),
    .o_full(o_full),
    .o_empty(o_empty)
  );
endmodule
/* verilator coverage_on */
