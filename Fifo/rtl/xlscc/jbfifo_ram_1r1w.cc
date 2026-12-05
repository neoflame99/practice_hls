#include "xls_int.h"

using Address = XlsInt<8, false>;
using Word = XlsInt<32, false>;

struct Empty {};

// XLScc lowers aggregate fields in reverse order in IR tuples.
struct RamCommand {
    bool re;
    bool we;
    Word word;
    Address wr_addr;
    Address rd_addr;
};

struct ReadRequest {
    Empty mask;
    Address addr;
};

struct WriteRequest {
    Empty mask;
    Word word;
    Address addr;
};

struct RamResponse {
    Word word;
};

class JbFifoRam1R1WPorts {
public:
    __xls_channel<RamCommand, __xls_channel_dir_In> command;
    __xls_channel<Word, __xls_channel_dir_Out> data;
    __xls_channel<ReadRequest, __xls_channel_dir_Out> read_request;
    __xls_channel<WriteRequest, __xls_channel_dir_Out> write_request;
    __xls_channel<RamResponse, __xls_channel_dir_In> response;
    __xls_channel<Empty, __xls_channel_dir_In> write_done;

#pragma hls_top
    void Step() {
        const RamCommand cmd = command.read();
        if (cmd.re)
            read_request.write({Empty(), cmd.rd_addr});
        if (cmd.we)
            write_request.write({Empty(), cmd.word, cmd.wr_addr});

        Word result = 0;
        if (cmd.re)
            result = response.read().word;
        if (cmd.we)
            write_done.read();
        data.write(result);
    }
};
