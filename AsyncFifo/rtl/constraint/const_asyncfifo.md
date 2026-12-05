## Frequencies for clocks
# periods
- derating_factor: 0.7
- wclk_p: 1 ns * derating_factor
- rclk_p: 0.8 ns * derating_factor

# input/output delay
- in_delay_factor: 0.35
- out_delay_factor: 0.35
- set_input_delay: 
   for wclk domain: wclk_p * in_delay_factor 
   for rclk domain: rclk_p * in_delay_factor
- set_output_delay: 
   for wclk domain: wclk_p * out_delay_factor 
   for rclk domain: rclk_p * out_delay_factor

# tech library
- ASAP7 RVT 
- ASAP7 LVT
- First, use RVT for synthesis and if there are timing violations with RVT then try to synthesize the design with LVT. 

# Report
- Making a report about timing and area.

