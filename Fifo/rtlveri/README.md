# JbFifo XLS RTL simulation

The synthesis RTL top is `JbFifo` in `../rtl/jbfifo.sv`, fixed at 32 bits by 256 SRAM
words. Input and output use ready/valid handshakes at the rising edge of
`clk`. Reset is active-low and asynchronous. `o_empty` and `o_full` track
SRAM occupancy. The pending input and output words sit outside that count.

## SRAM mapping

The generator reads the `hls_mem` pragma in `src/jbfifo.h`.

| SystemC pragma | XLS RAM kind | Organization |
| --- | --- | --- |
| `#pragma hls_mem singleport` | `1RW` | Two 128×32 banks, selected by the low address bit |
| `#pragma hls_mem 1R1W` | `1R1W` | One 256×32 bank with independent read and write ports |

For `1RW`, a write takes priority if both operations target the same
bank. At a rising edge of its gated clock, each SRAM samples a write when
`we=1` and a read when `we=0`. Writes commit on the following falling
edge using the sampled address and data. The `1R1W` model can read and write different
addresses on the same edge. Both configurations use
`JbFifoSramClockGate`, which latches `we | re` while the FIFO clock is
low and ANDs the latched enable with that clock. The SRAM models sample
read requests at the rising edge and update read data at the following
falling edge, half a clock period later. XLS consumes each response at the
next rising edge with its one-cycle request-to-response schedule.

## SRAM access implementation

The default is `SRAM_ACCESS=simple`. XLScc still generates FIFO control.
The selected `JbFifoMemory` wrapper connects address, write data, read data,
and read/write requests directly to SRAM and the existing clock gate.
This path adds no SRAM response skid buffer or channel handshake logic.
The FIFO input pending and output hold registers retain backpressure state.

Use `SRAM_ACCESS=skid` to generate the XLScc streaming RAM adapter and
apply `ram_configurations`, including its read-response skid buffer.
This is independent of the SystemC `hls_mem` pragma, which selects
1RW versus 1R1W.

```sh
make -C rtl SRAM_ACCESS=simple rtl verify
make -C rtl SRAM_ACCESS=skid rtl verify
```

CMake exposes the same choice as `JBFIFO_SRAM_ACCESS`, and
`make -C syn SRAM_ACCESS=simple sta` forwards the selection.
FDO on the RAM adapter applies in skid mode. Simple mode has a
combinational XLScc controller and direct SystemVerilog SRAM wiring.

## External SRAM connection

`JbFifo` exports SRAM signals. The generated simulation wrapper
`jbfifo_top.sv` instantiates `JbFifoTop`, which connects a `JbFifo`
controller to the half-cycle SRAM models outside it. Verilator uses
`JbFifoTop` as its SystemC top and generates `VJbFifoTop`.

| Port | Width | Connection |
| --- | --- | --- |
| sram_clk | 2 | Gated clock for each bank |
| sram_we, sram_re | 2 each | Bank request enables |
| sram_rd_addr, sram_wr_addr | 16 each | 8-bit slice per bank |
| sram_wr_data | 64 | 32-bit write data per bank |
| sram_rd_data | 64 | 32-bit read data per bank, input to JbFifo |

Bank 0 uses the low slice and bank 1 the high slice. In 1RW mode the
read/write address outputs are identical, their high address bit is zero,
and each external SRAM connects one shared 7-bit address. A WE-only macro
uses sram_we and the gated sram_clk. sram_re also exposes the controller's
read request. In 1R1W mode bank 0 has independent 8-bit read/write
addresses and enables, and bank 1 outputs are zero. Tie its unused read
data input slice to zero.

Clock gates remain in JbFifo. The SRAM models sample requests at gated
posedge, commit writes and return reads at gated negedge. The controller
consumes the response at the next main-clock posedge.

## Build and run

From the FIFO project directory, with CMake, Verilator, XLScc and the same
SystemC, UVM-SystemC, Connections, AC Types, CRAVE, Boost and FC4SC
dependencies as `cveri`:

```sh
cmake -S rtlveri -B rtlveri/build/systemc -DCMAKE_BUILD_TYPE=Release
cmake --build rtlveri/build/systemc
ctest --test-dir rtlveri/build/systemc --output-on-failure
```

CMake generates the pragma-selected RTL in the build directory. A pragma
change triggers reconfiguration and regeneration on the next build.
Set `XLS_BIN` if XLScc and the XLS tools are outside `/opt/xls`. Use the
CMake dependency variables in `CMakeLists.txt` for libraries installed in
other locations.

Verilator uses its SystemC backend. The copied testbench binds
`VJbFifoTop` ports to the SystemC clock and signals, bridges the original
one-slot Connections TLM channels, and reuses the UVM stimulus,
scoreboard, and coverage. CTest writes SystemC VCD and UCIS reports for
the order and full tests into the build directory.

## Regenerate the RTL in the source tree

```sh
make -C rtl
```

In skid mode, the Makefile compiles the controller and RAM adapter from
`rtl/xlscc`. Their top functions use `#pragma hls_top`. XLS codegen
applies the selected `--ram_configurations` mapping. The Makefile also
selects the corresponding SystemVerilog memory hierarchy.

## Synthesis, FDO and STA

The default target period is 1000 ps (1 ns). CMake passes the same period
to XLS scheduling and the SystemC testbench. Override with
`CLOCK_PERIOD_PS` in Make or `JBFIFO_CLOCK_PERIOD_PS` in CMake.

```sh
make -C rtl
make -C rtl USE_FDO=true
make -C syn synth
make -C syn sta
make -C syn openroad-sta OPENROAD=/path/to/openroad
make -C rtl verify
```

The default code generator is `$HOME/xls/bazel-bin/xls/tools/codegen_main`,
following `user_examples/sysc_test/mulacc`. XLScc, Yosys and OpenSTA use
`/opt/xls`. Override `CODEGEN`, `XLS_BIN`, `YOSYS`, `STA`, and
`OPENROAD` as needed. The delay model is `asap7_rvt` and Liberty is
ASAP7 RVT SS. Override both consistently for another VT or corner.
The installed clean-upstream code generator has a proc FDO assertion
failure on this design, so the default uses the local extended generator.

`USE_FDO=true` enables feedback-directed scheduling for the RAM adapter.
Its default iteration count is two, configurable through `FDO_ITERATIONS`.
The FIFO control function remains combinational. XLS logs, IR and the RAM schedule/signature are under `rtl/build`.
Synthesis and STA scripts are under `syn`, and their outputs are under
`syn/build`.
Use an absolute `OUT=/path/to/output` for a separate configuration.

Yosys synthesizes `JbFifo`, including its controller and clock gating.
SRAM models are outside this boundary and included only in simulation.
STA treats the SRAM pins as top-level data ports with the selected I/O
budget. Integration STA must provide the actual SRAM interface timing.
Reports estimate pre-layout timing without extracted wire parasitics.

`sta.tcl` runs in standalone OpenSTA or OpenROAD's embedded OpenSTA.
It reads the mapped netlist and Liberty, applies the clock period, and
reports setup timing. OpenROAD must be supplied separately when its
executable is unavailable. Reports are `syn/build/area.rpt`, `syn/build/timing.rpt`, and
`syn/build/openroad_timing.rpt`.
