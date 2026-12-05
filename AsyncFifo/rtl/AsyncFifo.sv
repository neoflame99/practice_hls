// Dual-clock state and memory around the combinational XLScc pointer steps.
module AsyncFifo #(
  parameter int W = 32
) (
  input  wire         wclk,
  input  wire         wrstn,
  input  wire         rclk,
  input  wire         rrstn,
  input  wire [W-1:0] din,
  input  wire         din_valid,
  output wire         din_ready,
  output wire [W-1:0] dout,
  output wire         dout_valid,
  input  wire         dout_ready,
  output logic        o_full,
  output logic        o_empty
);
  // The XLScc steps use asyncfifo::kAddressWidth == 3.
  localparam int AddrWidth = 3;
  localparam int Depth = 1 << AddrWidth;

  logic [W-1:0] fifo [0:Depth-1];
  logic [AddrWidth-1:0] wptr, rptr, wgray, rgray;
  (* async_reg = "true" *) logic [AddrWidth-1:0] rgray_meta, rgray_sync;
  (* async_reg = "true" *) logic [AddrWidth-1:0] wgray_meta, wgray_sync;
  wire [AddrWidth-1:0] next_wptr, next_rptr, next_wgray, next_rgray;
  wire next_full, next_empty;
  wire write_fire = din_valid && din_ready;
  wire read_fire = dout_valid && dout_ready;
  logic output_pending;
  logic [W-1:0] output_data;
  logic [W-1:0] selected_data;
  // Prefetch into the pending word, even when the consumer is stalled.
  wire read_advance = rrstn && !o_empty && (!output_pending || read_fire);

  assign din_ready = wrstn && !o_full;
  assign dout_valid = rrstn && output_pending;
  assign dout = output_data;

  // XLScc packs the returned C++ fields in reverse declaration order.
  AsyncFifoWriteStep write_step (
    .pointer(wptr), .synced_gray(rgray_sync), .accepted(write_fire),
    .out({next_full, next_wgray, next_wptr})
  );
  AsyncFifoReadStep read_step (
    .pointer(rptr), .synced_gray(wgray_sync), .accepted(read_advance),
    .out({next_empty, next_rgray, next_rptr})
  );

  always_ff @(posedge wclk) begin
    if (write_fire)
      fifo[wptr] <= din;
  end

  // Decode the read address once per word and share it across all data bits.
  always_comb begin
    selected_data = '0;
    for (int slot = 0; slot < Depth; slot++)
      selected_data |= fifo[slot] & {W{rptr == AddrWidth'(slot)}};
  end

  always_ff @(posedge rclk) begin
    if (read_advance)
      output_data <= selected_data;
  end

  always_ff @(posedge wclk or negedge wrstn) begin
    if (!wrstn) begin
      wptr       <= '0;
      wgray      <= '0;
      rgray_meta <= '0;
      rgray_sync <= '0;
      o_full     <= 1'b0;
    end else begin
      wptr       <= next_wptr;
      wgray      <= next_wgray;
      rgray_meta <= rgray;
      rgray_sync <= rgray_meta;
      o_full     <= next_full;
    end
  end

  always_ff @(posedge rclk or negedge rrstn) begin
    if (!rrstn) begin
      rptr       <= '0;
      rgray      <= '0;
      wgray_meta <= '0;
      wgray_sync <= '0;
      o_empty    <= 1'b1;
      output_pending <= 1'b0;
    end else begin
      rptr       <= next_rptr;
      rgray      <= next_rgray;
      wgray_meta <= wgray;
      wgray_sync <= wgray_meta;
      o_empty    <= next_empty;
      output_pending <= read_advance || (output_pending && !read_fire);
    end
  end
endmodule
