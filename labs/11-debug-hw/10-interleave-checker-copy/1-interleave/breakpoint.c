#include "rpi.h"
#include "rpi-interrupts.h"
#include "asm-helpers.h"
#include "bit-support.h"
#include "breakpoint.h"

// make sure that cp14 (DSCR) is enabled (p13-7)

cp_asm(cp14_dscr, p14, 0, c0, c1, 0);

void brkpt_match_init(void) {
    // copied the code watchpoint on to enable monitor-mode :) 
    uint32_t dscr = cp14_dscr_get();
    // configure for monitor-mode rmw 
    dscr = bit_clr(dscr, 14); // select monitor debug-mode 
    dscr = bit_set(dscr, 15); // enable the mode 
    // write back to cp14
    cp14_dscr_set(dscr);
    // spec recommends prefetch flush
    prefetch_flush(); 
}

// set match on <addr>
//
// for simplicity: for matching we use breakpoint 1 
// (bcr1 p13-17 and bvr1 p13-16) so dont't conflict 
// with single-stepping.   
// use cheat sheet 13-26 
cp_asm_set(cp14_bvr1, p14, 0, c0, c1, 4)
cp_asm_set(cp14_bcr1, p14, 0, c0, c1, 5)
void brkpt_match_set(uint32_t addr) {
    // disable bcr1 first, bit 0 = 0
    cp14_bcr1_set(0);
    // load the instruction address into bvr1
    cp14_bvr1_set(addr);
    uint32_t bcr1 = 0; // just set to 0 to disable linking 
    bcr1 = bits_set(bcr1, 21, 22, 0b00);  // Bits [21:22] 0b00 
    bcr1 = bits_set(bcr1, 14, 15, 0b00); // [14:15] 0b00 secure/non-secure
    bcr1 = bits_set(bcr1, 5, 8, 0b1111); // byte address select [5:8]
    bcr1 = bits_set(bcr1, 1, 2, 0b11);  // Bits [1:2] 0b11 privileged or User 
    bcr1 = bit_set(bcr1, 0); // bit [0] breakpoint enable 
    cp14_bcr1_set(bcr1);
    // spec recommend prefetch flush
    prefetch_flush();
}

// turn off match faults (clear bcr1)
void brkpt_match_stop(void) {
    cp14_bcr1_set(0);   // clear bcr1 to disable the breakpoint.
    // spec recommend prefetch flush
    prefetch_flush();
}

// return the match addr (bvr1)
// use cheat sheet 13-26 
cp_asm_get(cp14_bcr1, p14, 0, c0, c1, 5);
cp_asm_get(cp14_bvr1, p14, 0, c0, c1, 4);
uint32_t brkpt_match_get(void) { // page 13-26
    // get the control register content
    uint32_t bcr = cp14_bcr1_get(); // page 13-9 monitor debug mode bit set 
    // check if the enable bit (bit 0) is set
    if (bit_is_off(bcr, 0)) {
        return 0; // if breakpoint is disabled, return 0 to pass the test
    }
    return cp14_bvr1_get(); // return the actual address
}


// set mismatch on <addr>
//
// for simplicity: for matching we use breakpoint 0. 
// so set bcr0 and bvr0.
cp_asm_set(cp14_bvr0, p14, 0, c0, c0, 4);
cp_asm_set(cp14_bcr0, p14, 0, c0, c0, 5);
void brkpt_mismatch_set(uint32_t addr) {
    // very similar to watchpoint on 13-16 :) 
    // staff_brkpt_mismatch_set(addr); 
    // disable BCR0 first to ensure safe programming 
    cp14_bcr0_set(0); // disable BCR0 first
    // load the address to compare against into BVR0  
    cp14_bvr0_set(addr); 
    // configure BCR0 for mismatch 
    uint32_t bcr = 0; 
    // bits [22:21]: Meaning of BVR. 0b10 = IMVA Mismatch [cite: 1588, 1600]
    bcr = bits_set(bcr, 21, 22, 0b10); // bit [21:22] mismatch 
    bcr = bits_set(bcr, 14, 15, 0b00); //. bit [14:15] secure/non-secure
    bcr = bits_set(bcr, 5, 8, 0b1111); // bit [5:8] byte address select b1111. for standard mismatch test
    bcr = bits_set(bcr, 1, 2, 0b11); // byte [1:2] privilidged or user
    bcr = bit_set(bcr, 0); // breakpoint enable [0]
    // Write the built control word to BCR0
    cp14_bcr0_set(bcr); // built control word 
    // spec recommends prefetch flush 
    prefetch_flush();
}

// this will mismatch on the first instruction at user level.
void brkpt_mismatch_start(void) { // mismatch logic on bvr 
    // check dcsr 
    uint32_t dscr = cp14_dscr_get(); //  
    // bit 15 is Monitor debug-mode enable
    if (bit_is_off(dscr, 15)) {
        dscr = bit_clr(dscr, 14); // select Monitor-mode (bit 14=0)
        dscr = bit_set(dscr, 15); // enable Monitor-mode (bit 15=1)
        cp14_dscr_set(dscr);    
        // spec recommends prefetch flush 
        prefetch_flush();         
    }
    // uise  brp0 to trigger a fault on the next instruction executed 
    brkpt_mismatch_set(0);
}

// turn off mismatching: clear bcr0
void brkpt_mismatch_stop(void) {
    // clear BCR0 to disable the mismatch breakpoint.
    // setting bit 0 to 0 specifically disables the event.
    cp14_bcr0_set(0);
    prefetch_flush();
}

// was this a breakpoint fault? (either mismatch or match)
// check IFSR bits (p 3-66) to see it was a debug fault.
// check DSCR bits (13-11) to see if it was a breakpoint
int brkpt_fault_p(void) { // 13-11 
    // return staff_brkpt_fault_p();
    //  current DSCR value.
    uint32_t dscr = cp14_dscr_get();
    // page 13-11 Check the Method of Entry bits [5:2].
    if (bits_get(dscr, 2, 5) == 0b0001) {   // 0b0001 = A breakpoint occurred.
        return 1;
    }
    return 0;
}
