yosys -import
foreach rtl $::env(ASYNCFIFO_RTL) {
    read_verilog -sv $rtl
}
set liberty $::env(ASYNCFIFO_LIBERTY)
set target_ps [expr {min($::env(WCLK_NOMINAL_PS), $::env(RCLK_NOMINAL_PS)) *
    $::env(DERATING_FACTOR)}]
puts "ABC delay target: $target_ps ps (shorter derated clock period)"
read_liberty -lib -ignore_miss_func -setattr blackbox $liberty
hierarchy -check -top AsyncFifo
synth -top AsyncFifo -flatten -noabc
delete {t:$scopeinfo}
dfflibmap -liberty $liberty
abc -liberty $liberty -D $target_ps -script \
    "+strash;fraig;scorr;dc2;dch,-f;map,-M,1,$target_ps;topo;buffer;topo;stime;upsize;stime;dnsize;stime"
clean
check -assert -mapped
yosys tee -o $::env(ASYNCFIFO_AREA) stat -liberty $liberty
write_verilog -noattr -noexpr $::env(ASYNCFIFO_NETLIST)
