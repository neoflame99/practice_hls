# Shared by OpenROAD's embedded OpenSTA and standalone OpenSTA.
read_liberty $::env(XLS_LIBERTY)
read_verilog $::env(XLS_NETLIST)
link_design JbFifo
puts "External SRAM is outside JbFifo. SRAM port delays use the configured I/O budget."
set_cmd_units -time ps
create_clock -name fifo_clk -period $::env(XLS_PERIOD_PS) [get_ports clk]
set non_clock_inputs [lsearch -inline -all -not -exact [all_inputs] [get_ports clk]]
set data_inputs [lsearch -inline -all -not -exact $non_clock_inputs [get_ports rstn]]
set io_delay [expr {$::env(XLS_PERIOD_PS) * $::env(XLS_IO_DELAY_PERCENT) / 100.0}]
puts "Input/output delay: $io_delay ps ($::env(XLS_IO_DELAY_PERCENT) percent of clock period)"
set_input_delay $io_delay -clock fifo_clk $data_inputs
set_output_delay $io_delay -clock fifo_clk [all_outputs]
set_clock_gating_check -setup 0 -hold 0 [get_clocks fifo_clk]
report_clock_min_period
report_worst_slack -max
report_tns
report_checks -path_delay max -format full_clock_expanded
report_worst_slack -min
report_checks -path_delay min -format full_clock_expanded
report_check_types -max_slew -max_capacitance
exit
