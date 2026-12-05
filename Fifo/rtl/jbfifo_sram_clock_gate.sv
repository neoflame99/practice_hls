module JbFifoSramClockGate (
  input  logic clk,
  input  logic we, re,
  output wire  sram_clk
);
  logic clock_enable;

  // Hold the enable throughout the high phase to pass a full clock pulse.
  always_latch begin
    if (!clk)
      clock_enable = we | re;
  end

  assign sram_clk = clk & clock_enable;
endmodule
