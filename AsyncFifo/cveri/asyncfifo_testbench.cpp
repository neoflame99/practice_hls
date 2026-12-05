#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include <systemc>
#include <uvm>

#include <ac_int.h>
#include <connections/connections.h>

#ifdef ASYNCFIFO_RTL
#include "AsyncFifoRtl.h"
#else
#include "asyncfifo.h"
#endif

using namespace sc_core;
using namespace uvm;

namespace {

using Data = ac_int<32, false>;
// Count the usable memory slots, the DUT's pending read word, and both FAST_SIM port slots.
#ifdef ASYNCFIFO_RTL
constexpr unsigned kDepth = 8; // AsyncFifo.sv uses a three-bit address.
#else
constexpr unsigned kDepth = AsyncFifo<32>::DEP;
#endif
constexpr unsigned kCapacity = (kDepth - 1) + 1 + 2;
constexpr unsigned kOrderCount = 128;
constexpr unsigned kRandomRounds = 16;

enum class Port { input, output };

struct Transfer {
    Port port;
    Data data;
};

struct FifoInterface : sc_module {
    sc_clock wclk;
    sc_clock rclk;
    sc_signal<bool> wrstn{"wrstn"};
    sc_signal<bool> rrstn{"rrstn"};
    sc_signal<bool> empty{"empty"};
    sc_signal<bool> full{"full"};
    Connections::Combinational<Data> input{"input"};
    Connections::Combinational<Data> output{"output"};
    tlm::tlm_analysis_port<Transfer> observations{"observations"};
    const sc_time quiet_window;

#if SC_VERSION_MAJOR < 3
    SC_HAS_PROCESS(FifoInterface);
#endif
    FifoInterface(sc_module_name name, unsigned write_ps, unsigned read_ps)
        : sc_module(name),
          wclk("wclk", sc_time(write_ps, SC_PS)),
          rclk("rclk", sc_time(read_ps, SC_PS)),
          quiet_window(8 * std::max(write_ps, read_ps), SC_PS) {
        SC_THREAD(reset_write);
        sensitive << wclk.posedge_event();
        SC_THREAD(reset_read);
        sensitive << rclk.posedge_event();
    }

    void push(Data data) {
        input.Push(data);
        observations.write({Port::input, data});
    }

    void pop() {
        const Data data = output.Pop();
        observations.write({Port::output, data});
    }

    bool await_flags(bool expected_full, bool expected_empty) {
        const sc_time deadline = sc_time_stamp() + quiet_window;
        while (full.read() != expected_full || empty.read() != expected_empty) {
            if (sc_time_stamp() >= deadline)
                return false;
            wait(deadline - sc_time_stamp(), full.value_changed_event() | empty.value_changed_event());
        }
        return true;
    }

    void expect_empty() {
        if (!await_flags(false, true))
            UVM_ERROR("FIFO_EMPTY", "Timed out waiting for o_empty=1 and o_full=0");
        wait(quiet_window);
        Data unexpected;
        if (output.PeekNB(unexpected) || !empty.read() || full.read())
            UVM_ERROR("FIFO_EMPTY", "Expected output channel empty, o_empty=1 and o_full=0");
    }

private:
    void reset_write() {
        wrstn.write(false);
        input.ResetWrite();
#ifdef ASYNCFIFO_RTL
        input.ResetRead();
#endif
        wait(quiet_window);
        wait(wclk.negedge_event());
        wrstn.write(true);
    }

    void reset_read() {
        rrstn.write(false);
        output.ResetRead();
#ifdef ASYNCFIFO_RTL
        output.ResetWrite();
#endif
        wait(quiet_window);
        wait(rclk.negedge_event());
        rrstn.write(true);
    }
};

struct FifoTop : sc_module {
    FifoInterface vif;

#ifdef ASYNCFIFO_RTL
    FifoTop(sc_module_name name, unsigned write_ps, unsigned read_ps)
        : sc_module(name), vif("vif", write_ps, read_ps),
          dut("rtl", vif.wclk, vif.rclk, vif.wrstn, vif.rrstn, vif.full, vif.empty,
              vif.input, vif.output) {}

    bool finish() { return dut.finish(); }

private:
    AsyncFifoRtl dut;
#else
    FifoTop(sc_module_name name, unsigned write_ps, unsigned read_ps)
        : sc_module(name), vif("vif", write_ps, read_ps) {
        dut.wclk(vif.wclk);
        dut.rclk(vif.rclk);
        dut.wrstn(vif.wrstn);
        dut.rrstn(vif.rrstn);
        dut.o_empty(vif.empty);
        dut.o_full(vif.full);
        dut.ch_din(vif.input);
        dut.ch_dout(vif.output);
    }

private:
    AsyncFifo<32> dut{"dut"};
#endif
};

using InterfaceConfig = uvm_config_db<FifoInterface*>;

FifoInterface* get_interface(uvm_component* component) {
    FifoInterface* vif = nullptr;
    if (!InterfaceConfig::get(component, "", "vif", vif) || !vif)
        UVM_FATAL("CONFIG", "Missing AsyncFifo interface for " + component->get_full_name());
    return vif;
}

struct Request : uvm_sequence_item {
    using uvm_sequence_item::uvm_sequence_item;
    UVM_OBJECT_UTILS(Request);

    Port port = Port::input;
    Data data = 0;
};

struct PortSequencer : uvm_sequencer<Request> {
    explicit PortSequencer(uvm_component_name name) : uvm_sequencer(name) {}
    UVM_COMPONENT_UTILS(PortSequencer);
};

class PortDriver : public uvm_driver<Request> {
public:
    explicit PortDriver(uvm_component_name name) : uvm_driver(name) {}
    UVM_COMPONENT_UTILS(PortDriver);

    void build_phase(uvm_phase&) override { vif = get_interface(this); }

    void run_phase(uvm_phase&) override {
        while (true) {
            Request request;
            seq_item_port->get_next_item(request);
            if (request.port == Port::input)
                vif->push(request.data);
            else
                vif->pop();
            seq_item_port->item_done();
        }
    }

private:
    FifoInterface* vif = nullptr;
};

class FifoMonitor : public uvm_monitor, public tlm::tlm_analysis_if<Transfer> {
public:
    uvm_analysis_export<Transfer> observations{"observations"};
    uvm_analysis_port<Transfer> transfers{"transfers"};

    explicit FifoMonitor(uvm_component_name name) : uvm_monitor(name) {
        observations.bind(*this);
    }
    UVM_COMPONENT_UTILS(FifoMonitor);

    void build_phase(uvm_phase&) override { vif = get_interface(this); }
    void connect_phase(uvm_phase&) override { vif->observations.bind(observations); }
    void write(const Transfer& transfer) override { transfers.write(transfer); }

private:
    FifoInterface* vif = nullptr;
};

class FifoScoreboard : public uvm_subscriber<Transfer> {
public:
    explicit FifoScoreboard(uvm_component_name name) : uvm_subscriber(name) {}
    UVM_COMPONENT_UTILS(FifoScoreboard);

    unsigned expected_count = 0;

    void write(const Transfer& transfer) override {
        if (transfer.port == Port::input) {
            ++inputs;
            expected.push_back(transfer.data);
            if (expected.size() > kCapacity)
                UVM_ERROR("FIFO_OVERFLOW", "Too many accepted words without a matching read");
            return;
        }

        ++outputs;
        if (expected.empty()) {
            UVM_ERROR("FIFO_UNDERFLOW", "Received a word with no accepted input");
            return;
        }
        if (expected.front() != transfer.data) {
            UVM_ERROR("FIFO_ORDER", "Read #" + std::to_string(outputs) +
                ": expected " + expected.front().to_string(AC_HEX) +
                ", got " + transfer.data.to_string(AC_HEX));
        }
        expected.pop_front();
    }

    void check_phase(uvm_phase&) override {
        const std::string counts = "Expected " + std::to_string(expected_count) +
            " transfers each way, observed " + std::to_string(inputs) + " inputs, " +
            std::to_string(outputs) + " outputs and " + std::to_string(expected.size()) +
            " pending words";
        if (inputs != expected_count || outputs != expected_count || !expected.empty()) {
            UVM_ERROR("FIFO_COUNT", counts);
        } else {
            UVM_INFO("FIFO_COUNT", counts, UVM_LOW);
        }
    }

private:
    std::deque<Data> expected;
    unsigned inputs = 0;
    unsigned outputs = 0;
};

struct VirtualSequencer : uvm_sequencer<> {
    explicit VirtualSequencer(uvm_component_name name) : uvm_sequencer(name) {}
    UVM_COMPONENT_UTILS(VirtualSequencer);

    PortSequencer* input = nullptr;
    PortSequencer* output = nullptr;
    FifoInterface* vif = nullptr;

    void build_phase(uvm_phase&) override { vif = get_interface(this); }
};

class FifoEnv : public uvm_env {
public:
    explicit FifoEnv(uvm_component_name name) : uvm_env(name) {}
    UVM_COMPONENT_UTILS(FifoEnv);

    VirtualSequencer* coordinator = nullptr;
    FifoScoreboard* scoreboard = nullptr;

    void build_phase(uvm_phase&) override {
        coordinator = VirtualSequencer::type_id::create("coordinator", this);
        coordinator->input = PortSequencer::type_id::create("input_sequencer", this);
        coordinator->output = PortSequencer::type_id::create("output_sequencer", this);
        input_driver = PortDriver::type_id::create("input_driver", this);
        output_driver = PortDriver::type_id::create("output_driver", this);
        monitor = FifoMonitor::type_id::create("monitor", this);
        scoreboard = FifoScoreboard::type_id::create("scoreboard", this);
    }

    void connect_phase(uvm_phase&) override {
        input_driver->seq_item_port.connect(coordinator->input->seq_item_export);
        output_driver->seq_item_port.connect(coordinator->output->seq_item_export);
        monitor->transfers.connect(scoreboard->analysis_export);
    }

private:
    PortDriver* input_driver = nullptr;
    PortDriver* output_driver = nullptr;
    FifoMonitor* monitor = nullptr;
};

struct TransferSequence : uvm_sequence<Request> {
    explicit TransferSequence(const std::string& name) : uvm_sequence(name) {}
    UVM_OBJECT_UTILS(TransferSequence);

    std::vector<Data> words;
    unsigned reads = 0;
    std::vector<unsigned> idle_cycles;
    sc_time clock_period = SC_ZERO_TIME;

    void body() override {
        const Port port = words.empty() ? Port::output : Port::input;
        const auto count = words.empty() ? reads : words.size();
        for (std::size_t i = 0; i < count; ++i) {
            if (!idle_cycles.empty() && idle_cycles[i] != 0)
                wait(clock_period * idle_cycles[i]);
            auto* request = Request::type_id::create("request", get_sequencer());
            request->port = port;
            if (port == Port::input)
                request->data = words[i];
            start_item(request);
            finish_item(request);
            Request::type_id::destroy(request);
        }
    }
};

enum class Scenario { order, full, random };

class FifoVirtualSequence : public uvm_sequence<> {
public:
    explicit FifoVirtualSequence(const std::string& name) : uvm_sequence(name) {}
    UVM_OBJECT_UTILS(FifoVirtualSequence);

    Scenario scenario = Scenario::order;
    unsigned seed = 1;

    void body() override {
        sequencer = dynamic_cast<VirtualSequencer*>(get_sequencer());
        if (!sequencer || !sequencer->input || !sequencer->output)
            UVM_FATAL("CONFIG", "AsyncFifo virtual sequence requires both port sequencers");

        auto* vif = sequencer->vif;
        if (!vif->wrstn.read())
            wait(vif->wrstn.posedge_event());
        if (!vif->rrstn.read())
            wait(vif->rrstn.posedge_event());
        vif->expect_empty();

        if (scenario == Scenario::order)
            check_order();
        else if (scenario == Scenario::full)
            check_full();
        else
            check_random();

        vif->expect_empty();
    }

private:
    VirtualSequencer* sequencer = nullptr;

    void check_order() {
        TransferSequence send("send");
        TransferSequence receive("receive");
        for (unsigned i = 0; i < kOrderCount; ++i) {
            // Include adjacent identical words as well as 32-bit edge values.
            const unsigned index = i / 2;
            send.words.emplace_back(index % 2 == 0 ? index : 0xffffffffu - index);
        }
        receive.reads = kOrderCount;
        sc_join writer;
        writer.add_process(sc_spawn([&] { send.start(sequencer->input, this); }, "send_words"));
        receive.start(sequencer->output, this);
        if (writer.process_count() != 0)
            writer.wait();
    }

    void check_random() {
        std::mt19937 rng(seed);
        UVM_INFO("FIFO_RANDOM", "Seed " + std::to_string(seed) + ", rounds " +
            std::to_string(kRandomRounds), UVM_LOW);
        for (unsigned round = 0; round < kRandomRounds; ++round) {
            check_full(&rng);
            sequencer->vif->expect_empty();
        }
    }

    void randomize_gaps(TransferSequence& sequence, std::mt19937* rng, const sc_time& period) {
        if (!rng)
            return;
        sequence.clock_period = period;
        const auto count = sequence.words.empty() ? sequence.reads : sequence.words.size();
        std::uniform_int_distribution<unsigned> gap(0, 12);
        for (std::size_t i = 0; i < count; ++i)
            sequence.idle_cycles.push_back(gap(*rng));
    }

    void check_full(std::mt19937* rng = nullptr) {
        auto* vif = sequencer->vif;
        const auto fill_word = [rng](unsigned index) {
            return rng ? Data((*rng)()) : Data(0xa5000000u | index);
        };
        TransferSequence fill("fill");
        for (unsigned i = 0; i < kCapacity - 1; ++i)
            fill.words.push_back(fill_word(i));
        randomize_gaps(fill, rng, vif->wclk.period());
        fill.start(sequencer->input, this);
        if (!vif->await_flags(true, false))
            UVM_ERROR("FIFO_FULL", "Timed out waiting for the filled FIFO to assert full");

        TransferSequence stage("stage");
        stage.words.push_back(fill_word(kCapacity - 1));
        randomize_gaps(stage, rng, vif->wclk.period());
        stage.start(sequencer->input, this);

        TransferSequence pending("pending");
        pending.words.push_back(rng ? fill_word(kCapacity) : Data(0xffffffffu));
        sc_join writer;
        writer.add_process(sc_spawn([&] { pending.start(sequencer->input, this); }, "blocked_write"));
        std::uniform_int_distribution<unsigned> stall_windows(1, 4);
        wait(vif->quiet_window * (rng ? stall_windows(*rng) : 1));
        if (writer.process_count() == 0 || !vif->full.read() || vif->empty.read()) {
            UVM_ERROR("FIFO_FULL", "Expected a blocked write, o_full=1 and o_empty=0 at " +
                std::to_string(kCapacity) + " outstanding words");
        } else {
            UVM_INFO("FIFO_FULL", "Extra write blocked at " + std::to_string(kCapacity) +
                " outstanding words", UVM_LOW);
        }

        TransferSequence release("release");
        release.reads = 1;
        release.start(sequencer->output, this);
        if (writer.process_count() != 0)
            writer.wait();
        UVM_INFO("FIFO_RESUME", "Pending word accepted after releasing one output slot", UVM_LOW);

        TransferSequence drain("drain");
        drain.reads = kCapacity - 1;
        randomize_gaps(drain, rng, vif->rclk.period());
        drain.start(sequencer->output, this);
        if (!rng)
            wait(vif->quiet_window);
        TransferSequence last("last");
        last.reads = 1;
        randomize_gaps(last, rng, vif->rclk.period());
        last.start(sequencer->output, this);
    }
};

template <Scenario scenario>
class FifoTest : public uvm_test {
public:
    explicit FifoTest(uvm_component_name name) : uvm_test(name) {}

    void build_phase(uvm_phase&) override { env = FifoEnv::type_id::create("env", this); }

    void run_phase(uvm_phase& phase) override {
        phase.raise_objection(this);
        constexpr unsigned rounds = scenario == Scenario::random ? kRandomRounds : 1;
        env->scoreboard->expected_count = scenario == Scenario::order
            ? kOrderCount : rounds * (kCapacity + 1);
        FifoVirtualSequence sequence("scenario");
        sequence.scenario = scenario;
        uvm_config_db<unsigned>::get(this, "", "random_seed", sequence.seed);
        sequence.start(env->coordinator);
        phase.drop_objection(this);
    }

private:
    FifoEnv* env = nullptr;
};

struct AsyncFifoOrderTest : FifoTest<Scenario::order> {
    explicit AsyncFifoOrderTest(uvm_component_name name) : FifoTest(name) {}
    UVM_COMPONENT_UTILS(AsyncFifoOrderTest);
};

struct AsyncFifoFullTest : FifoTest<Scenario::full> {
    explicit AsyncFifoFullTest(uvm_component_name name) : FifoTest(name) {}
    UVM_COMPONENT_UTILS(AsyncFifoFullTest);
};

struct AsyncFifoRandomTest : FifoTest<Scenario::random> {
    explicit AsyncFifoRandomTest(uvm_component_name name) : FifoTest(name) {}
    UVM_COMPONENT_UTILS(AsyncFifoRandomTest);
};

// A 50% duty cycle needs at least two ticks at 1 ps resolution.
constexpr unsigned kMinPeriodPs = 2;
constexpr unsigned kMaxWritePeriodPs = 1000;
constexpr unsigned kMaxReadPeriodPs = 800;

bool parse_unsigned(std::string_view text, unsigned& value) {
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    return result.ec == std::errc{} && result.ptr == end;
}

bool parse_period(std::string_view text, unsigned& period_ps, unsigned max_period_ps) {
    return parse_unsigned(text, period_ps) &&
        period_ps >= kMinPeriodPs && period_ps <= max_period_ps;
}

} // namespace

int sc_main(int argc, char** argv) {
    unsigned write_ps = kMaxWritePeriodPs;
    unsigned read_ps = kMaxReadPeriodPs;
    unsigned seed = 1;
    if (argc > 5 || (argc > 2 && !parse_period(argv[2], write_ps, kMaxWritePeriodPs)) ||
        (argc > 3 && !parse_period(argv[3], read_ps, kMaxReadPeriodPs)) ||
        (argc > 4 && !parse_unsigned(argv[4], seed))) {
        std::cerr << "Usage: asyncfifo_testbench [UVM_TEST [WRITE_PS [READ_PS [SEED]]]]\n"
                  << "WRITE_PS must be 2–1000, READ_PS 2–800, and SEED an unsigned integer\n";
        return EXIT_FAILURE;
    }

    sc_set_time_resolution(1, SC_PS);
    FifoTop top("tb", write_ps, read_ps);
    InterfaceConfig::set(nullptr, "*.env.*", "vif", &top.vif);
    uvm_config_db<unsigned>::set(nullptr, "*", "random_seed", seed);
    uvm_root::get()->set_timeout(sc_time(100, SC_US));
    run_test(argc > 1 ? argv[1] : "AsyncFifoOrderTest");
#ifdef ASYNCFIFO_RTL
    if (!top.finish()) {
        std::cerr << "Could not write functional.csv\n";
        return EXIT_FAILURE;
    }
#endif
    const auto* reports = uvm_report_server::get_server();
    return reports->get_severity_count(UVM_ERROR) || reports->get_severity_count(UVM_FATAL)
        ? EXIT_FAILURE : EXIT_SUCCESS;
}
