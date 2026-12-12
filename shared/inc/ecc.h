//-- ECC Function designed for HLS(High Level Synthesis).
//--  
//-- ECC: SEC/DED(Single Error Correction and Double Error Detection)
//-- Reference: 
//--    1) https://lawofnumber.tistory.com/entry/%ED%95%B4%EB%B0%8D%EC%BD%94%EB%93%9C-%EC%9B%90%EB%A6%AC%EC%99%80-%ED%8C%A8%EB%A6%AC%ED%8B%B0-%EC%97%B0%EC%82%B0%EC%9D%84-%ED%99%9C%EC%9A%A9%ED%95%9C-ECC-%EC%97%90%EB%9F%AC-%EA%B2%80%EC%B6%9C-%EC%9B%90%EB%A6%AC
//--    2) https://blaxsior-repository.tistory.com/152
//-- 
//-- 

#ifndef _JB_ECC_H_ 
#define _JB_ECC_H_

#include <ac_int.h>
#ifndef __SYNTHESIS__
#include <stdio.h>
#include <iostream>
#include <bitset>

using namespace std;
#endif

template <int Width>
bool ecc_xor_reduce(const ac_int<Width, false>& value) {
#if defined(__AC_INT_COMPAT_H__) && defined(XLS_INT_H)
    // The XLScc ac_int compatibility header aliases XlsInt.
    bool parity = false;
    #pragma hls_unroll yes
    for (int bit = 0; bit < Width; ++bit) {
        parity = parity != value[bit];
    }
    return parity;
#else
    return value.xor_reduce();
#endif
}

template <int W, int P>
ac_int<W+P+1,false> enc_ecc(ac_int<W,false> dat){
    const unsigned T = P+W+1;
    ac_int<T,false> enc_dat = 0;
    ac_int<T,false> ext_dat = 0;
   
#ifndef __SYNTHESIS__
    cout <<"T: " << T << ", P: " << P << endl;
#endif
    static_assert( 1ULL<<P >= P+W+1, "template paramter P is not enough. check 2^P >= P+W+1.");

    // W=8, 8+4+1 = 13
    // 1 , 2 , 3 , 4 , 5 , 6 , 7 , 8 , 9 , 10, 11, 12,
    // p1, p2, d0, p3, d1, d2, d3, p4, d4, d5, d6, d7,
    // p1: 1 ^ 3 ^ 5 ^ 7 ^ 9 ^ 11 
    // p2: 2 ^ 3 ^ 6 ^ 7 ^10 ^ 11   /2 -> 1^ 1 ^ 3 ^ 3 ^ 5 ^ 5
    // p3: 4 ^ 5 ^ 6 ^ 7 ^12        /4 -> 1^ 1 ^ 1 ^ 1 ^ 3 
    // p4: 8 ^ 9 ^ 10^ 11^12        /8 -> 1^ 1 ^ 1 ^ 1 ^ 1
    #pragma hls_unroll yes
    for(int i=3, j=0; i < T; ++i){
        if( i & (i-1)){
            ext_dat[i] = dat[j++];
        }
    }
#ifndef __SYNTHESIS__
    cout << hex << "dat: " << dat <<", ext_dat: " << ext_dat << dec<< endl;
#endif
    
    ac_int<P,false> parity=0;
    #pragma hls_unroll yes
    for(int l=0 ; l < P; ++l){
        #pragma hls_unroll yes
        for(int k=(1<<l) ; k < T; k++ ){
            int i = k >> l;
            ac_int<1,false> sel = i & 0x1;
            parity[l] = parity[l] ^ (sel * ext_dat[k]);
        }
    }

#ifndef __SYNTHESIS__
    cout << hex << "parity: " << bitset<P>( parity) << dec<< endl;
#endif

    enc_dat = ext_dat;
    #pragma hls_unroll yes
    for(int l=0; l < P; l++ ){
        int i = 1 << l;
        enc_dat[i] = parity[l];
    }
    enc_dat[0] = ecc_xor_reduce(enc_dat);
#ifndef __SYNTHESIS__
    cout << hex << "enc: " << bitset<T>( enc_dat ) <<", " << enc_dat << dec<< endl;
#endif

    return enc_dat;
}

template <int W, int P>
ac_int<W,false> dec_ecc(ac_int<W+P+1,false> enc_dat, bool& sec, bool& ded){
    const unsigned T = P+W+1;
    ac_int<W,false> dec_dat = 0;
    ac_int<P,false> syndrome= 0;
    ac_int<1,false> ded_parity=0;
   
#ifndef __SYNTHESIS__
    cout <<"T: " << T << ", P: " << P << endl;
#endif
    static_assert( 1ULL<<P >= P+W+1, "template paramter P is not enough. check 2^P >= P+W+1.");


    // W=8, 8+4+1 = 13
    // 1 , 2 , 3 , 4 , 5 , 6 , 7 , 8 , 9 , 10, 11, 12,
    // p1, p2, d0, p3, d1, d2, d3, p4, d4, d5, d6, d7,
    // p1: 1 ^ 3 ^ 5 ^ 7 ^ 9 ^ 11 
    // p2: 2 ^ 3 ^ 6 ^ 7 ^10 ^ 11   /2 -> 1^ 1 ^ 3 ^ 3 ^ 5 ^ 5
    // p3: 4 ^ 5 ^ 6 ^ 7 ^12        /4 -> 1^ 1 ^ 1 ^ 1 ^ 3 
    // p4: 8 ^ 9 ^ 10^ 11^12        /8 -> 1^ 1 ^ 1 ^ 1 ^ 1
    #pragma hls_unroll yes
    for(int l=0 ; l < P; ++l){
        #pragma hls_unroll yes
        for(int k=(1<<l) ; k < T; k++ ){
            int i = k >> l;
            ac_int<1,false> sel = i & 0x1;
            syndrome[l] = syndrome[l] ^ (sel * enc_dat[k]);
        }
    }
    ded_parity = ecc_xor_reduce(enc_dat);
//-- +----------+------------+-----------------------------------------------------------+
//-- | Syndrome | ded_parity | 판정 및 처리                                              |
//-- +----------+------------+-----------------------------------------------------------+
//-- |    0     |    0       | Normal or no error 
//-- |   ≠ 0    |    1       | 1~(T-1) 중 단일 비트 오류. syndrome이 가리키는 비트를 반전
//-- |   0      |    1       | 전체 패리티 bit[0]만 오류. 데이터는 정상
//-- |   ≠ 0    |    0       | 이중 비트 오류 검출. 보정하지 않음
//-- +----------+------------+-----------------------------------------------------------+

    ac_int<T,false> crr_dat = 0;
    #pragma hls_unroll yes
    for(int i=0; i < T; ++i){
        ac_int<1,false> sel = (ded_parity==1 && syndrome == i);
        crr_dat[i] = sel ^ enc_dat[i];
    }
    sec = ded_parity==1;
    ded = ded_parity==0 && syndrome!=0;

    #pragma hls_unroll yes
    for(int i=3, j=0; i < T; ++i){
        if( i & (i-1)){
            dec_dat[j++] = crr_dat[i];
        }
    }

#ifndef __SYNTHESIS__
    cout << hex << "dec_dat: " << dec_dat <<", crr_dat: " << crr_dat << dec<< endl;
#endif

    return dec_dat;
}

#endif
