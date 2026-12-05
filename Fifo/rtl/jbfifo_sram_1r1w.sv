// Requests are sampled at posedge. Writes commit and reads return at negedge.
module JbFifoSram1R1W (
  input logic clk,
  input logic [7:0] rd_addr, wr_addr,
  input logic [31:0] wr_data,
  input logic we, re,
  output logic [31:0] rd_data
);
  logic [31:0] mem [0:255];
  logic [31:0] read_data;
  logic read_pending;
  logic write_pending;
  logic [7:0] write_addr;
  logic [31:0] write_data;

  always_ff @(posedge clk) begin
    read_pending <= re;
    write_pending <= we;
    if (we) begin
      write_addr <= wr_addr;
      write_data <= wr_data;
    end
    if (re)
      read_data <= mem[rd_addr];
  end

  always_ff @(negedge clk) begin
    if (write_pending)
      mem[write_addr] <= write_data;
    if (read_pending)
      rd_data <= read_data;
  end
endmodule
