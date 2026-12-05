# AsyncFifo RTL verification

`asyncfifo_top.sv` wraps the 32-bit `rtl/AsyncFifo.sv` DUT and exposes its clocks, resets, ready/valid channels, and status flags. Verilator generates the `Vasyncfifo_top` SystemC module. The `AsyncFifoRtl` adapter connects that module to the Connections FAST_SIM channels in `cveri/asyncfifo_testbench.cpp`. It drives inputs on each domain's falling edge and samples the RTL handshake on its rising edge.

The testbench uses the same UVM sequencers, drivers, monitor, and scoreboard for the SystemC DUT and the RTL DUT. The RTL adapter checks that output valid and data hold during backpressure. The coverage report cross-checks the RTL pin handshake counts against the UVM scoreboard totals.

## Run the RTL regression

Use CMake 3.21 or later, a C++17 compiler, Python 3.9 or later, Verilator with its CMake package and `verilator_coverage`, SystemC, UVM-SystemC, MatchLib Connections, and AC Types. The flow was tested with Verilator 5.048, SystemC 3.0.2, and UVM-SystemC 1.0-beta6.

From the AsyncFifo directory, configure and run the complete regression with coverage.

```sh
cmake -S rtlveri -B rtlveri/build
cmake --build rtlveri/build --target check --parallel
```

For dependencies installed in custom locations, pass `-DSYSTEMC_HOME=...`, `-DUVM_SYSTEMC_HOME=...`, `-DCONNECTIONS_HOME=...`, and `-DAC_TYPES_HOME=...` to the configure command.

| Scenario | Write/read periods (ps) | Checks |
| --- | --- | --- |
| Order | 600/800 and 1000/600 | 128 words per run, repeated data, ordering, and final empty |
| Full | 600/800 and 1000/600 | Full with the producer idle, blocked write, resume after a read, and final drain of all 11 words |
| Random, seed 101 | 1000/800 | 16 fill/stall/drain rounds with random data and gaps |
| Random, seed 202 | 640/760 | Same scenario with a faster write clock |
| Random, seed 303 | 920/420 | Same scenario with a faster read clock |

The randomized suite uses 32-bit payloads, idle gaps of 0–12 local clock periods, and a blocked-write observation window of 8–32 slower clock periods. The scoreboard checks every word and the status checks wait for full or empty within a bounded time. The command line accepts write periods of 2–1000 ps and read periods of 2–800 ps.

After building, rerun a registered test with its complete UVM log.

```sh
ctest --test-dir rtlveri/build -V -R '^asyncfifo_random_fast_write$'
```

## Read the coverage report

| Path under `rtlveri/build/coverage` | Contents |
| --- | --- |
| `REPORT.md` | UVM results, per-file code coverage, and functional bin hit counts |
| `annotated/*.sv` | Verilator point counts next to the RTL source |
| `merged.dat`, `merged.info` | Merged Verilator counters and LCOV export |
| `ctest.xml` | CTest status and UVM logs for all seven tests |
| `asyncfifo_*/coverage.dat`, `asyncfifo_*/functional.csv` | Per-test code and functional coverage |

The `check` target builds the model from the RTL already in `rtl/`, executes CTest, and merges the results after the suite passes. For each port, functional coverage has four bins for the `VALID × READY` combinations, sampled on the corresponding rising edge while the port is out of reset. Code coverage includes the single-file FIFO RTL, including its pointer calculations. Toggle coverage counts the two bit transition directions separately. The regression covers digital FIFO behavior with startup reset and five clock pairs. CDC sign-off, timing sign-off, and mid-stream reset are outside this suite.
