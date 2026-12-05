#pragma once

#include <array>
#include <cstdint>
#include <fstream>

#include "Vasyncfifo_top.h"
#include "verilated_cov.h"

class AsyncFifoRtl : public sc_core::sc_module {
public:
    using Data = ac_int<32, false>;

#if SC_VERSION_MAJOR < 3
    SC_HAS_PROCESS(AsyncFifoRtl);
#endif
    AsyncFifoRtl(sc_core::sc_module_name name, sc_core::sc_clock& wclk, sc_core::sc_clock& rclk,
                 sc_core::sc_signal<bool>& wrstn, sc_core::sc_signal<bool>& rrstn,
                 sc_core::sc_signal<bool>& full, sc_core::sc_signal<bool>& empty,
                 Connections::Combinational<Data>& input, Connections::Combinational<Data>& output)
        : sc_module(name), wclk(wclk), rclk(rclk), wrstn(wrstn), rrstn(rrstn),
          full(full), empty(empty), input(input), output(output) {
        dut.wclk(wclk);
        dut.rclk(rclk);
        dut.wrstn(wrstn);
        dut.rrstn(rrstn);
        dut.din(din);
        dut.din_valid(din_valid);
        dut.din_ready(din_ready);
        dut.dout(dout);
        dut.dout_valid(dout_valid);
        dut.dout_ready(dout_ready);
        dut.o_full(full);
        dut.o_empty(empty);

        SC_METHOD(write_edge);
        sensitive << wclk;
        dont_initialize();
        SC_METHOD(read_edge);
        sensitive << rclk;
        dont_initialize();
    }

    bool finish() {
        dut.final();
        VerilatedCov::write("coverage.dat");
        std::ofstream report("functional.csv");
        report << "port,valid,ready,hits\n";
        for (unsigned valid = 0; valid <= 1; ++valid) {
            for (unsigned ready = 0; ready <= 1; ++ready) {
                report << "write," << valid << ',' << ready << ',' << writes[2 * valid + ready] << '\n';
                report << "read," << valid << ',' << ready << ',' << reads[2 * valid + ready] << '\n';
            }
        }
        report.close();
        return static_cast<bool>(report);
    }

private:
    sc_core::sc_clock& wclk;
    sc_core::sc_clock& rclk;
    sc_core::sc_signal<bool>& wrstn;
    sc_core::sc_signal<bool>& rrstn;
    sc_core::sc_signal<bool>& full;
    sc_core::sc_signal<bool>& empty;
    Connections::Combinational<Data>& input;
    Connections::Combinational<Data>& output;
    sc_core::sc_signal<uint32_t> din{"din"};
    sc_core::sc_signal<uint32_t> dout{"dout"};
    sc_core::sc_signal<bool> din_valid{"din_valid"};
    sc_core::sc_signal<bool> din_ready{"din_ready"};
    sc_core::sc_signal<bool> dout_valid{"dout_valid"};
    sc_core::sc_signal<bool> dout_ready{"dout_ready"};
    Vasyncfifo_top dut{"asyncfifo_top"};
    std::array<std::uint64_t, 4> writes{};
    std::array<std::uint64_t, 4> reads{};
    bool read_stalled = false;
    uint32_t stalled_data = 0;

    // Drive on the falling edge. On the rising edge both the bridge and RTL
    // see the pins before the Verilated model publishes its updated outputs.
    void write_edge() {
        if (!wclk.read()) {
            Data next;
            const bool available = wrstn.read() && input.PeekNB(next);
            din_valid.write(available);
            if (available)
                din.write(next.to_uint());
            return;
        }
        if (!wrstn.read())
            return;

        const bool valid = din_valid.read();
        const bool ready = din_ready.read();
        ++writes[2 * valid + ready];
        Data accepted;
        if (valid && ready && (!input.PopNB(accepted) || accepted.to_uint() != din.read()))
            UVM_FATAL("RTL_BRIDGE", "Write handshake did not match the input channel");
    }

    void read_edge() {
        if (!rclk.read()) {
            dout_ready.write(rrstn.read() && output.fifo.nb_can_put());
            return;
        }
        if (!rrstn.read()) {
            read_stalled = false;
            return;
        }

        const bool valid = dout_valid.read();
        const bool ready = dout_ready.read();
        const auto data = dout.read();
        ++reads[2 * valid + ready];
        if (read_stalled && (!valid || data != stalled_data))
            UVM_ERROR("RTL_STALL", "RTL changed output valid or data while stalled");
        read_stalled = valid && !ready;
        stalled_data = data;
        if (valid && ready && !output.PushNB(Data(data)))
            UVM_FATAL("RTL_BRIDGE", "Read handshake had no space in the output channel");
    }
};
