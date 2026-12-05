#include "xls_int.h"

using Address = XlsInt<7, false>;
using Word = XlsInt<32, false>;

struct Empty {};

// XLScc lowers these fields in reverse order. The request IR tuple is
// (address, write data, write mask, read mask, write enable, read enable).
struct RamCommand {
    bool re;
    bool we;
    Word word;
    Address addr;
};

struct RamRequest {
    bool re;
    bool we;
    Empty read_mask;
    Empty write_mask;
    Word word;
    Address addr;
};

struct RamResponse {
    Word word;
};

class JbFifoRam1RwPorts {
public:
    __xls_channel<RamCommand, __xls_channel_dir_In> command;
    __xls_channel<Word, __xls_channel_dir_Out> data;
    __xls_channel<RamRequest, __xls_channel_dir_Out> request;
    __xls_channel<RamResponse, __xls_channel_dir_In> response;
    __xls_channel<Empty, __xls_channel_dir_In> write_done;

#pragma hls_top
    void Step() {
        const RamCommand cmd = command.read();
        request.write({cmd.re, cmd.we, Empty(), Empty(), cmd.word, cmd.addr});
        Word result = 0;
        if (cmd.re)
            result = response.read().word;
        if (cmd.we)
            write_done.read();
        data.write(result);
    }
};
