set_cmd_units -time ps
set wclk_period [expr {$::env(WCLK_NOMINAL_PS) * $::env(DERATING_FACTOR)}]
set rclk_period [expr {$::env(RCLK_NOMINAL_PS) * $::env(DERATING_FACTOR)}]

create_clock -name wclk -period $wclk_period [get_ports wclk]
create_clock -name rclk -period $rclk_period [get_ports rclk]
set_clock_groups -asynchronous -group [get_clocks wclk] -group [get_clocks rclk]

foreach {clock period inputs outputs} [list \
    wclk $wclk_period {din[*] din_valid} {din_ready o_full} \
    rclk $rclk_period {dout_ready} {dout[*] dout_valid o_empty}] {
    set input_delay [expr {$period * $::env(IN_DELAY_FACTOR)}]
    set output_delay [expr {$period * $::env(OUT_DELAY_FACTOR)}]
    # The spec provides one value each; use it for both min and max analysis.
    set_input_delay -clock $clock $input_delay [get_ports $inputs]
    set_output_delay -clock $clock $output_delay [get_ports $outputs]
    puts [format "%s period=%.2f ps, input delay=%.2f ps, output delay=%.2f ps" \
        $clock $period $input_delay $output_delay]
}
