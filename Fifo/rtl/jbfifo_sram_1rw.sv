// Requests are sampled at posedge. Writes commit and reads return at negedge.
// Replace with a compatible macro wrapper
// when targeting a technology with a 128x32 single-port macro.
module JbFifoSram1Rw (
  input logic clk,
  input logic [6:0] addr,
  input logic [31:0] wr_data,
  input logic we,
  output logic [31:0] rd_data
);
  logic [31:0] mem [0:127];
  logic [31:0] read_data;
  logic read_pending;
  logic write_pending;
  logic [6:0] write_addr;
  logic [31:0] write_data;

  always_ff @(posedge clk) begin
    read_pending <= !we;
    write_pending <= we;
    if (we) begin
      write_addr <= addr;
      write_data <= wr_data;
    end else
      read_data <= mem[addr];
  end

  always_ff @(negedge clk) begin
    if (write_pending)
      mem[write_addr] <= write_data;
    if (read_pending)
      rd_data <= read_data;
  end
endmodule
