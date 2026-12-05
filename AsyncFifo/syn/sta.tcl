if {[catch {
    read_liberty $::env(ASYNCFIFO_LIBERTY)
    read_verilog $::env(ASYNCFIFO_NETLIST)
    link_design AsyncFifo
    source ../rtl/constraint/asyncfifo.sdc

    puts "\nTiming coverage"
    check_setup -verbose
    puts "\nGlobal slack"
    report_worst_slack -max -digits 2
    report_tns -max -digits 2
    report_worst_slack -min -digits 2
    report_tns -min -digits 2
    foreach clock {wclk rclk} {
        puts "\n$clock worst setup path"
        report_checks -path_group $clock -path_delay max -format full_clock_expanded -digits 2
        puts "\n$clock worst hold path"
        report_checks -path_group $clock -path_delay min -format full_clock_expanded -digits 2
    }
    puts "\nElectrical violations"
    report_check_types -max_slew -max_capacitance -violators -digits 2
} error]} {
    puts stderr $error
    exit 1
}
