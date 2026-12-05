#ifndef ASYNCFIFO_GRAY_CODE_H
#define ASYNCFIFO_GRAY_CODE_H

#include <ac_int.h>

template <int W>
inline ac_int<W, false> bin2gray(ac_int<W, false> binary) {
    return binary ^ (binary >> 1);
}

template <int W>
inline ac_int<W, false> gray2bin(ac_int<W, false> gray) {
    ac_int<W, false> binary = gray;
    // Each XOR step doubles the number of Gray bits in each prefix.
    #pragma hls_unroll yes
    for (unsigned shift = 1; shift < static_cast<unsigned>(W); shift <<= 1) {
        binary ^= binary >> shift;
    }
    return binary;
}

#endif
