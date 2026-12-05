# JbFifo

JbFifo is a single-clock, SRAM-based FIFO with user-selectable data width and storage depth in its SystemC model. It accepts and delivers words in the same order through ready/valid handshakes. If the consumer stalls, the FIFO holds the pending output word stable. Once storage and the input holding slot fill, it applies backpressure to the producer.

## 1. Source and Design Functionality

[src/jbfifo.h](src/jbfifo.h) defines `JbFifo<W, D>`. Choose `W`, the number of bits per word, and `D`, the number of SRAM words, as compile-time template arguments. For example, this declaration creates a FIFO with 128 SRAM words, each 64 bits wide.

```cpp
#include "jbfifo.h"

// Member of the parent SystemC module
JbFifo<64, 128> fifo{"fifo"};
```

| User setting | Meaning | Source implementation |
| --- | --- | --- |
| `W` | Data width in bits | SRAM words and MatchLib Connections channels use unsigned `ac_int<W, false>` |
| `D` | SRAM depth in words | The SystemC model allocates two banks of `D/2` words. Use an even depth of at least four words with the current bank address types |

The shipped SystemVerilog RTL and both regression harnesses use a fixed **32-bit × 256-word** configuration. The RTL generation flow reads the SRAM organization from the header. Selecting a different `W` or `D` in SystemC does not resize the RTL.

| SystemC port | RTL port | Behavior |
| --- | --- | --- |
| `clk`, `rstn` | `clk`, `rstn` | A single rising-edge clock and an active-low asynchronous reset |
| `ch_din` | `din`, `din_valid`, `din_ready` | Accepts a word on the rising edge when input valid and ready are both asserted |
| `ch_dout` | `dout`, `dout_valid`, `dout_ready` | Transfers a word on the rising edge when output valid and ready are both asserted |
| `o_empty`, `o_full` | `o_empty`, `o_full` | Indicate SRAM occupancy of zero or `D` words, respectively. Both flags are low during reset |

The SystemC model uses `PopNB()` and `PushNB()` to service the channels. Read and write pointers wrap at `D` and address SRAM as a circular buffer. Each pointer's low bit selects the bank, and the remaining bits select the word within that bank.

An SRAM write advances the write pointer and increases occupancy. An SRAM read advances the read pointer and decreases occupancy. Occupancy stays constant when a read and a write occur together. The RTL also has space for one pending input word and one pending output word. The DUT can therefore hold up to **258 outstanding words**, and the testbench observes saturation at **260 words** because its input and output TLM channels each hold one additional word. A prefetched word can keep `dout_valid` asserted while SRAM occupancy is zero.

### SRAM Organization

`rtl/memory_type.py` reads the `hls_mem` pragma in [src/jbfifo.h](src/jbfifo.h) to select the RTL SRAM configuration.

| Pragma | RTL SRAM organization | Concurrent reads and writes |
| --- | --- | --- |
| `#pragma hls_mem singleport` (default) | Two 128 × 32 1RW banks. Address bit 0 selects the bank, and bits [7:1] address a word within it | A read and a write can proceed in different banks. In the same bank, the write takes priority and the read is deferred |
| `#pragma hls_mem 1R1W` | One 256 × 32 1R1W bank with independent 8-bit read and write addresses | A read and a write can access different addresses in the same cycle |

The SystemC model implements a two-bank memory array and bank conflict logic. Changing the pragma selects the SRAM organization used by the RTL generator.

### SRAM Simulation Models

`JbFifo` is the synthesis top and exports the SRAM clock, enables, addresses, and data. The `JbFifoTop` simulation wrapper connects these ports to behavioral models. Each active bank uses `JbFifoSramClockGate`, which latches `we | re` while the main clock is low and passes a full clock pulse when an access is requested.

| Simulation model | Request sampled on the rising edge of `sram_clk` |
| --- | --- |
| [JbFifoSram1Rw](rtl/jbfifo_sram_1rw.sv) | A shared 7-bit address. `we=1` selects write and `we=0` selects read on a gated pulse |
| [JbFifoSram1R1W](rtl/jbfifo_sram_1r1w.sv) | Independent 8-bit read and write addresses. `re` and `we` independently enable the two operations. The RTL asserts that concurrent accesses target different addresses |

Both models commit writes and update read data on the falling edge of the same gated pulse. With a 1 ns clock and 50% duty cycle, a request sampled at 0 ps produces read data at 500 ps in simulation, and the controller can use that response at the next main-clock rising edge at 1000 ps. The half-cycle update is behavioral. Physical timing depends on the selected SRAM macro and integration constraints. See [rtlveri/README.md](rtlveri/README.md) for per-bank wiring.

## 2. SystemC Verification Plan and Environment

[cveri/jbfifo_testbench.cpp](cveri/jbfifo_testbench.cpp) instantiates the SystemC model as `JbFifo<32, 256>` and connects it through MatchLib Connections and one-word TLM channels. A UVM-SystemC virtual sequence coordinates the input and output sequencers and drivers. The monitor forwards transfer and status events to a scoreboard, which queues accepted inputs in a `std::deque` and compares each output against the next expected word. It checks ordering, transfer counts, data integrity, saturation and recovery, and status after draining.

CRAVE generates constrained-random 32-bit payloads. Selected sequences send a word followed by its bitwise complement to exercise all data bits. The scoreboard checks that each output bit toggles at least once. FC4SC tracks 10 functional coverage bins for accepted input/output transfers, empty/partial/full outstanding-word counts, input blocking and resumption, and SRAM empty/partial/full status.

### Test Cases

| CTest name | UVM test | What it checks |
| --- | --- | --- |
| `jbfifo_testbench` | `FifoOrderTest` | Checks ordering and pointer wraparound through two 256-word fill-and-drain sequences, a partial drain followed by more writes, and a 2,048-word concurrent input/output stream. Compares 2,816 words in total and logs streaming throughput in words per clock |
| `jbfifo_full` | `FifoFullTest` | Fills the testbench path with 260 outstanding words and checks that the 261st input attempt stays blocked for 16 ns. Verifies that the same word is accepted when output consumption resumes, all 261 words are delivered in order, and the FIFO finishes empty |
| `jbfifo_randomize` | `FifoRandomizeTest` | Exercises CRAVE with a fixed seed of 42. Checks payload generation and bit transitions, then verifies that contradictory constraints requiring a value to be both 0 and 1 fail to solve |

## 3. Running the Verification

Run the commands below from the `Fifo/` directory containing this README. The builds require CMake 3.21 or newer and a C++17 compiler. Dependency search paths can be set with `SYSTEMC_HOME`, `UVM_SYSTEMC_HOME`, `CONNECTIONS_HOME` or `MATCHLIB_HOME`, `AC_TYPES_HOME`, `CRAVE_HOME`, and `FC4SC_HOME`. If CMake cannot locate the Boost package that CRAVE uses, add `-DBoost_DIR=/path/to/boost/cmake-package` at configure time. RTL verification also requires Verilator and the HLS tools listed below.

```sh
# SystemC model
cmake -S cveri -B cveri/build/release -DCMAKE_BUILD_TYPE=Release
cmake --build cveri/build/release
ctest --test-dir cveri/build/release --output-on-failure

# RTL and SRAM simulation models. Use a separate build directory for each configuration.
cmake -S rtlveri -B rtlveri/build/simple -DCMAKE_BUILD_TYPE=Release -DJBFIFO_SRAM_ACCESS=simple
cmake --build rtlveri/build/simple
ctest --test-dir rtlveri/build/simple --output-on-failure

# Reproduce the RTL full test with a specific seed
FIFO_SEED=17 ctest --test-dir rtlveri/build/simple -R '^jbfifo_full$' -V
```

To test `skid` mode, configure the RTL build with `JBFIFO_SRAM_ACCESS=skid` in a separate build directory and follow the same steps. To test 1R1W RTL using a separate header, make a copy with the `hls_mem 1R1W` pragma and configure with `-DJBFIFO_SYSTEMC_HEADER=/absolute/path/to/jbfifo.h`. The order and full tests use `FIFO_SEED=1` by default. CTest saves `jbfifo_order.vcd`, `jbfifo_full.vcd`, and their corresponding `*.ucis.xml` files in the build directory. The test executable returns a failure status if UVM reports an error or fatal event.

## 4. HLS Synthesis Conditions

[rtl/Makefile](rtl/Makefile) converts the C++ sources in [rtl/xlscc](rtl/xlscc/) to SystemVerilog through **XLScc → `opt_main` → `codegen_main`**. `JbFifoControl` is a combinational function marked with `#pragma hls_top`. It determines SRAM reads and writes and computes the next pointer and occupancy values and the input ready signal. [rtl/jbfifo.sv](rtl/jbfifo.sv) implements the registers and the input and output holding logic. The templates in [rtl/memory](rtl/memory/) connect the SRAM ports and clock gates.

| Setting | Implementation |
| --- | --- |
| `SRAM_ACCESS=simple` (default) | XLS generates the combinational controller. The SystemVerilog wrapper connects directly to the SRAM ports |
| `SRAM_ACCESS=skid` | Adds an XLS RAM adapter. `--block_from_class` generates the adapter proc, and `--ram_configurations` maps the 1RW or 1R1W request and response channels. The adapter uses `--pipeline_stages=2`, disables input and output flops, and uses an active-low asynchronous reset and a read-response skid buffer |
| `USE_FDO=true` | Enables feedback-directed scheduling for the `skid` RAM adapter using Yosys and OpenSTA. The default is `FDO_ITERATIONS=2` |

`XLS_BIN` defaults to `/opt/xls`. `CODEGEN` defaults to `$HOME/xls/bazel-bin/xls/tools/codegen_main`. Set `XLS_BIN`, `XLSCC`, `OPT_MAIN`, or `CODEGEN` as needed for your installation. The flow also requires Make and Python 3.

```sh
make -C rtl
make -C rtl OUT=/tmp/jbfifo-skid SRAM_ACCESS=skid rtl
# Requires an FDO-capable code generator and Yosys/OpenSTA
make -C rtl OUT=/tmp/jbfifo-skid-fdo SRAM_ACCESS=skid USE_FDO=true rtl
```

The generator writes RTL to `rtl/` by default. Set `OUT` to select another output directory. IR and, in `skid` mode, the RAM schedule, signature, and codegen log are saved under that directory's `build/` subdirectory. FDO RTL generation for the default 1RW `skid` configuration was verified with the local code generator.

## 5. Yosys Synthesis Results

[syn/Makefile](syn/Makefile) runs Yosys to flatten `JbFifo` and map it to standard cells using `dfflibmap` and ABC. [syn/sta.tcl](syn/sta.tcl) analyzes the mapped netlist with standalone OpenSTA or OpenROAD's embedded OpenSTA.

### Timing constraints

| Setting | Default and scope |
| --- | --- |
| `CLOCK_PERIOD_PS` | 1000 ps (1 ns, 1 GHz). Used as the `skid` RAM scheduling target, the Yosys ABC delay target, and the STA period for `fifo_clk`. RTL verification sets the period through `JBFIFO_CLOCK_PERIOD_PS`. SystemC model tests use a fixed 1 ns period |
| `DELAY_MODEL` | `asap7_rvt`, used for XLS RAM scheduling |
| `LIBERTY` | ASAP7 CCS SS standard-cell library. RVT is the default. For the comparison, each RTL run is mapped and analyzed with its own RVT or LVT Liberty file |
| `IO_DELAY_PERCENT` | 40%. Computes a 400 ps input and output budget at the default period. The delays reference the rising edge of `fifo_clk` and apply to both max and min analysis because the Tcl commands omit `-min` and `-max` |
| Clock gating checks | `set_clock_gating_check -setup 0 -hold 0` |

#### SRAM timing boundary

The current STA flow constrains the ports of `JbFifo` using an ideal main clock. `set_input_delay` covers `sram_rd_data` and the other inputs except `clk` and `rstn`. `set_output_delay` covers all outputs, including the SRAM addresses, enables, write data, and `sram_clk`. These budgets approximate the timing outside the FIFO. In particular, `sram_clk` is analyzed as an output relative to `fifo_clk` in this run.

Integration STA must link the actual SRAM macro Liberty views, propagate the clock relationship through the gate to each SRAM clock pin, and account for interconnect. Analyze address, enable, and write data against the macro's setup and hold requirements. For reads, use the macro's output timing arc and check the return path against the FIFO's capture edge. The simulation model's falling-edge update supplies no macro timing arcs. SRAM area, macro timing, generated-clock constraints, routed parasitics, and a reset deassertion arrival constraint are outside the scope of the comparison below.

#### Reproducing the RVT and LVT runs

From `Fifo/`, run the following commands. Separate build directories retain both mapped netlists and both STA reports.

```sh
for vt in rvt lvt; do
  make -C syn sta \
    RTL_OUT="$PWD/syn/build/$vt/rtl" BUILD_DIR="$PWD/syn/build/$vt" \
    CLOCK_PERIOD_PS=1000 IO_DELAY_PERCENT=40 SRAM_ACCESS=simple \
    USE_FDO=false DONT_USE_ARGS= \
    LIBERTY="/opt/xls/pdk/asap7/lib/asap7-sc7p5t_rev28_${vt}-ccs_ss_SS.lib"
done
```

Each directory contains `area.rpt`, `timing.rpt`, `JbFifo_mapped.v`, and `yosys.log`. [syn/synthesis_report.md](syn/synthesis_report.md) records results from the earlier design before the SRAM ports were exposed at the top level.

### Measured results

Both runs use the 32-bit, 256-word RTL, two 1RW banks, `SRAM_ACCESS=simple`, and a 1 ns clock with 400 ps input and output budgets. Yosys maps the FIFO logic and SRAM interface, including the clock gates. OpenSTA analyzes each mapped netlist with its matching ASAP7 CCS SS library.

| Metric | RVT | LVT |
| --- | ---: | ---: |
| Mapped standard cells | 671 | 674 |
| Flip-flops | 94 | 94 |
| Latches | 2 | 2 |
| Total mapped area (Liberty units) | 74.926620 | 74.532960 |
| Setup WNS (ps) | −58.16 | 0.00 |
| Setup TNS (ps) | −85.78 | 0.00 |
| Worst min-path slack (ps) | +77.17 | +55.93 |
| Worst reported slew slack (ps) | −50.17 | +3.73 |
| Worst setup path | Clock-gating latch to `sram_clk[1]` | `din_valid` to a clock-gating latch |

Mapped cell counts exclude four `$scopeinfo` metadata entries per run. RVT reports setup and slew violations. LVT meets the reported setup and slew checks, with setup WNS at 0.00 ps and less min-path margin than RVT. These results apply to the FIFO with the specified I/O budgets. The half-cycle SRAM simulation model provides no basis for a macro-level frequency claim.

## 6. RTL Verification Environment and Report

[rtlveri/CMakeLists.txt](rtlveri/CMakeLists.txt) generates the selected RTL in the build directory. Verilator's SystemC backend builds `JbFifoTop` as `VJbFifoTop`. The wrapper connects `JbFifo` to the matching SRAM simulation models, and the bridge in [rtlveri/jbfifo_testbench.cpp](rtlveri/jbfifo_testbench.cpp) connects the RTL ready/valid interface to the one-word TLM channels. The RTL harness uses the same UVM test cases, scoreboard checks, and coverage bins as the SystemC model harness. Verilator runs with `--assert` to check output stability under backpressure and SRAM port behavior.

The regression used 32-bit data, 256 SRAM words, a 1 ns clock, and the default Order/Full stimulus seed. FDO was disabled for the RTL regression.

| DUT | SRAM organization | Access mode | CTest cases passed | Order coverage | Full coverage |
| --- | --- | --- | ---: | ---: | ---: |
| SystemC model | Two 1RW banks | Native SystemC model | 3/3 | 6/10 | 10/10 |
| RTL | Two 1RW banks | `simple` | 3/3 | 6/10 | 10/10 |
| RTL | Two 1RW banks | `skid` | 3/3 | 6/10 | 10/10 |
| RTL | One 1R1W bank | `simple` | 3/3 | 6/10 | 10/10 |
| RTL | One 1R1W bank | `skid` | 3/3 | 6/10 | 10/10 |

All **15 CTest cases passed**. The four bins left unhit by the Order test cover full occupancy, SRAM full status, and input blocking and resumption. The Full test hit all four. The Randomize test checks payload generation and contributes no FIFO functional coverage. A separate 1RW `simple` Full run with `FIFO_SEED=17` also passed and hit all 10 bins.

Each Order run completed the 2,048-word streaming phase in 2,050 clock periods, yielding approximately **0.999 words per clock** under simultaneous input and output traffic.

For per-test results, inspect `Testing/Temporary/LastTest.log` and the `jbfifo_order.ucis.xml` and `jbfifo_full.ucis.xml` files in the build directory. The corresponding VCD files capture the SystemC test interface. See [rtlveri/README.md](rtlveri/README.md) for the external SRAM port mapping and RTL generation details.
