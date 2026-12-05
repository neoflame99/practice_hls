#include "xls_int.h"

using Count = XlsInt<9, false>;
using Pointer = XlsInt<8, false>;

// XLScc lowers C++ aggregate fields in reverse order in the IR tuple.
struct FifoStep {
    bool read;
    bool write;
    bool input_ready;
    bool input_pending;
    Pointer wptr;
    Pointer rptr;
    Count count;
};

#pragma hls_top
FifoStep JbFifoControl(Count count, Pointer rptr, Pointer wptr,
                      bool input_pending, bool input_valid,
                      bool output_valid, bool output_ready,
                       bool bank_conflict) {
    const bool input_ready = !input_pending;
    const bool accepted = input_ready && input_valid;
    const bool write = count < Count(256) && (input_pending || accepted);
    const bool stalled = output_valid && !output_ready;
    const bool read = count != Count(0) && !stalled && !(write && bank_conflict);

    return {read, write, input_ready, (input_pending || accepted) && !write,
            Pointer(wptr + Pointer(write)), Pointer(rptr + Pointer(read)),
            Count(count + Count(write) - Count(read))};
}
