// very dumb, simple interface to wrap up watchpoints better.
// only handles a single watchpoint.
#include "rpi.h"
#include "watchpoint.h"
#include "asm-helpers.h"
#include "bit-support.h"

// keep track of what we are watching.
static uint32_t watch_addr;

// was it a watchpoint fault?
//  1. use dfsr 3-64  to make sure it was a debug event.
//  2. and dscr 13-11: to make sure it was a watchpoint
cp_asm_get(cp15_dfsr, p15, 0, c5, c0, 0); 
cp_asm(cp14_dscr, p14, 0, c0, c1, 0);
int watchpt_fault_p(void) {
    // // use dfsr 3-64  to make sure it was a debug event.
    // uint32_t dfsr = cp15_dfsr_get();
    // if(!bit_isset(dfsr, 10)) return 0;
    // // [5:2] should be b0010 for watchpoint debug event arm 13-11 
    // uint32_t dscr = cp14_dscr_get();
    // if(bits_get(dscr, 2, 5) != 0b0010)
    //     return 0;

    // return 1;
    uint32_t dfsr = cp15_dfsr_get();
    // if(!bit_isset(dfsr, 10)) return 0;
    // check if the dscr says a watchpoint occurred. 
    uint32_t dscr = cp14_dscr_get();
    
    // [5:2] should be b0010 for watchpoint debug event arm 13-11 
    if(bits_get(dscr, 2, 5) == 0b0010) {
        return 1;
    }

    return 0;
}

// is it a load fault?
//  - use dfsr 3-64
int watchpt_load_fault_p(void) {
    if(!watchpt_fault_p())
        return 0;
    uint32_t dfsr = cp15_dfsr_get();
    // bit 11 set it was a store
    return (bit_get(dfsr, 11) == 0);
}

// get the pc of the fault.
//   - p13-34: use <wfar> (see 3-12) to get the fault pc 
// important:
//   - pay attention to the comment on 13-12 to see how to adjust!
// 13-26 cheet sheet
cp_asm_get(cp14_wfar, p14, 0, c0, c6, 0);

uint32_t watchpt_fault_pc(void) {
    // staff_watchpt_fault_pc();
    uint32_t wfar = cp14_wfar_get();
    // ARM state, the WFAR contains the address of the instruction causing it plus 0x8.
    return wfar - 0x8;
}
// 13-6 
cp_asm_get(cp15_far, p15, 0, c6, c0, 0);
// get the data address that caused the fault.
// use <far> 3-68 to get the fault addr.
uint32_t watchpt_fault_addr(void) {
    // The purpose of wfar is to hold the Virtual Address
    // of the instruction that caused the watchpoint
    return cp15_far_get();
}

// set a watch-point on <addr>: 
//  1. enable cp14 if not enabled.  
//     - MAKE SURE TO DO THIS FIRST.
//  2. set wcr0 (13-21), wvr0 (13-20)
//     - don't rmw -- just set it directly.
// Important: 
//  - make sure you handle subword accesses! 

// third arg is any of R0-R14 ARM registers.
cp_asm_set(cp14_wvr0, p14, 0, c0, c0, 6);
cp_asm_set(cp14_wvc0, p14, 0, c0, c0, 7);

int watchpt_on(uint32_t addr) {
    watch_addr = addr;
    // enable cp14 if not enabled 
    // debug status and cotrol register info found on p13-8 
    uint32_t dcsr = cp14_dscr_get();
    // set bits 15 (enable) and clear bit 14 (monitor debug-mode) 
    dcsr = bit_clr(dcsr, 14);
    dcsr = bit_set(dcsr, 15);
    // set wvr0 
    cp14_dscr_set(dcsr);
    cp14_wvr0_set(addr);
    // set wcr0
    uint32_t wcr0 = 0;
    wcr0 = bits_set(wcr0, 5, 8, 0b1111); // byte address select bits [8:5]
    wcr0 = bits_set(wcr0, 3, 4, 0b11); // load/store bits[4:3]
    wcr0 = bits_set(wcr0, 1, 2, 0b11); // user/supervisor bits [2:1]
    wcr0 = bit_set(wcr0, 0); // enable bits [0]
    cp14_wvc0_set(wcr0);
    // After finishing your modifications of cp14, make sure you do a prefetch_flush (see below) to make sure the processor refetches 
    prefetch_flush();
    return 1;
}
// staff_watchpt_on(addr);

// turn off watchpoint:
//   - check that <addr> is what we were watching.
//   - clear wcr0
int watchpt_off(uint32_t addr) {
    if(addr != watch_addr)
        panic("disabling invalid watchpoint %x, tracking %x\n", 
            addr, watch_addr);
    // clear wcr0
    cp14_wvc0_set(0);
    prefetch_flush();
    return 1;
}
