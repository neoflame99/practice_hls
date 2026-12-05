module JbFifoControl(
  input wire [8:0] count,
  input wire [7:0] rptr,
  input wire [7:0] wptr,
  input wire input_pending,
  input wire input_valid,
  input wire output_valid,
  input wire output_ready,
  input wire bank_conflict,
  output wire [28:0] out
);
  wire op_aid6;
  wire or_768;
  wire and_770;
  wire [8:0] valueid25id27__1;
  wire and_781;
  wire [8:0] countid27id29__1;
  wire [8:0] valueid25__1;
  wire [7:0] valueid17__1;
  wire [7:0] valueid17;
  wire [8:0] countid27id29id31id35__1;
  wire [7:0] rptrid19id21__1;
  wire [7:0] wptrid19id21__1;
  assign op_aid6 = ~count[8];
  assign or_768 = input_pending | input_valid;
  assign and_770 = op_aid6 & or_768;
  assign valueid25id27__1 = {8'h00, and_770};
  assign and_781 = count != 9'h000 & ~(output_valid & ~output_ready) & ~(and_770 & bank_conflict);
  assign countid27id29__1 = count + valueid25id27__1;
  assign valueid25__1 = {8'h00, and_781};
  assign valueid17__1 = {7'h00, and_781};
  assign valueid17 = {7'h00, and_770};
  assign countid27id29id31id35__1 = countid27id29__1 - valueid25__1;
  assign rptrid19id21__1 = rptr + valueid17__1;
  assign wptrid19id21__1 = wptr + valueid17;
  assign out = {countid27id29id31id35__1, rptrid19id21__1, wptrid19id21__1, or_768 & ~and_770, ~input_pending, and_770, and_781};
endmodule
