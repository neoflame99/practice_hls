
#ifndef _ASYNCFIFO_H_
#define _ASYNCFIFO_H_

#include <systemc.h>
#include <ac_int.h>
#include <connections/connections.h>
#include "gray_code.h"

template <unsigned W>
SC_MODULE( AsyncFifo ){
    sc_in<bool>  SC_NAMED(wclk );
    sc_in<bool>  SC_NAMED(wrstn);
    sc_in<bool>  SC_NAMED(rclk );
    sc_in<bool>  SC_NAMED(rrstn);
    sc_out<bool> SC_NAMED(o_empty);  // rclk side
    sc_out<bool> SC_NAMED(o_full );  // wclk side
    Connections::In <ac_int<W, false>> SC_NAMED(ch_din );
    Connections::Out<ac_int<W, false>> SC_NAMED(ch_dout);
    
    static constexpr unsigned DEP = 8;
    static constexpr unsigned ADR_BW = ac::log2_ceil<DEP>::val;
    bool fifo_full, fifo_empty;
    ac_int<ADR_BW,false> wpt, rpt;
    sc_signal<ac_int<ADR_BW,false>> gr_wpt, gr_rpt;
    sc_signal<ac_int<ADR_BW,false>> gr_wpt_syn[2], gr_rpt_syn[2];
    sc_signal<ac_int<W,false>> fifo[DEP];
    ac_int<W,false> wdat, rdat;

    SC_CTOR(AsyncFifo){
        SC_THREAD(write);
	    sensitive << wclk.pos();
	    async_reset_signal_is(wrstn, false);

	    SC_THREAD(read);
	    sensitive << rclk.pos();
	    async_reset_signal_is(rrstn, false);
    }

    void write(){
        // reset or init state
        ch_din.Reset();
        fifo_full = false;
        wpt    = 0;
        gr_wpt = 0;
        wdat   = 0;
        gr_rpt_syn[0] = 0;
        gr_rpt_syn[1] = 0;
        wait();
        while(1){
            ac_int<ADR_BW,false> rpt_g2b ;
            bool is_din = false;

            rpt_g2b = gray2bin(gr_rpt_syn[1].read());
            gr_rpt_syn[1] = gr_rpt_syn[0];
            gr_rpt_syn[0] = gr_rpt;

            if( !fifo_full ){
                is_din  = ch_din.PopNB(wdat);
            }
            if(is_din){
                fifo[wpt.to_uint()] = wdat;
            }
            wpt += ac_int<1,false>(is_din);
            gr_wpt = bin2gray( wpt );

            // Wrap the lookahead at the address width to reserve one slot.
            const ac_int<ADR_BW, false> next_wpt = wpt + 1;
            fifo_full = (next_wpt == rpt_g2b);
            o_full = fifo_full;

            wait();
        }
    }

    bool is_pending;
    void read(){
        // reset or init state
        ch_dout.Reset();
        fifo_empty = true;
        rpt    = 0;
        gr_rpt = 0;
        rdat   = 0;
        gr_wpt_syn[0] = 0;
        gr_wpt_syn[1] = 0;
        is_pending = false;
        wait();
        while(1){
            ac_int<ADR_BW,false> wpt_g2b;
            bool rpt_inc=false;

            wpt_g2b = gray2bin(gr_wpt_syn[1].read());
            gr_wpt_syn[1] = gr_wpt_syn[0];
            gr_wpt_syn[0] = gr_wpt;

            if( !fifo_empty && !is_pending ){
                rdat = fifo[rpt.to_uint()].read();
                is_pending = true;
                rpt_inc = true;
            }
            if( is_pending ){
                is_pending = !ch_dout.PushNB(rdat);
            }
            rpt += ac_int<1,false>(rpt_inc);

            gr_rpt = bin2gray( rpt );
            fifo_empty = (rpt == wpt_g2b);
            o_empty = fifo_empty;

            wait();
        }
    }

};

#endif
