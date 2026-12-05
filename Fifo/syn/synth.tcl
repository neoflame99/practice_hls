yosys -import
foreach rtl $::env(XLS_RTL) {
    read_verilog -sv $rtl
}
hierarchy -check -top JbFifo
# SRAM macros connect to top-level ports outside this synthesis boundary.
synth -top JbFifo -flatten
dfflibmap -liberty $::env(XLS_LIBERTY)
abc -liberty $::env(XLS_LIBERTY) -D $::env(XLS_PERIOD_PS) -script \
    "+strash;fraig;scorr;retime,$::env(XLS_PERIOD_PS);strash;dch,-f;map,-M,1,$::env(XLS_PERIOD_PS);topo;stime;buffer;topo;stime;minsize;stime;upsize;stime;dnsize;stime" \
    {*}$::env(DONT_USE_ARGS)
clean
yosys tee -o $::env(XLS_AREA_REPORT) stat -liberty $::env(XLS_LIBERTY)
write_verilog -noattr -noexpr $::env(XLS_NETLIST)
