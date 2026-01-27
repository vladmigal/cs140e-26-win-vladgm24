// take this simple test, make a copy of the timer code.
//  1. compute sha before interrupts on.
//  2. turn interrupts on.
//  3. recompute sha 1000x.
//  4. combines its input so aggressively: very hard to make any
//     mistake and have it pass.  
#include "rpi.h"
#include "sha256-fixed.h"

enum {
    // 1. Interrupt Controller Base and Registers
    IRQ_Base            = 0x2000B200,             // [cite: 140]
    IRQ_Disable_Basic   = IRQ_Base + 0x24,        // 

    // 2. ARM Timer Base and Registers
    ARM_Timer_Base      = 0x2000B400,             // [cite: 337]
    ARM_Timer_Load      = ARM_Timer_Base + 0x00,  // [cite: 341]
    ARM_Timer_Control   = ARM_Timer_Base + 0x08,  // [cite: 347, 384]
    ARM_Timer_IRQ_Clear = ARM_Timer_Base + 0x0C,  // [cite: 349, 396]
};
// enum {
//     ARM_Timer_Base      = 0x2000B400,
//     ARM_Timer_Load      = ARM_Timer_Base + 0x00, // p196
//     ARM_Timer_Value     = ARM_Timer_Base + 0x04, // read-only
//     ARM_Timer_Control   = ARM_Timer_Base + 0x08,

//     ARM_Timer_IRQ_Clear = ARM_Timer_Base + 0x0c,

//     // Errata fo p198: 
//     // neither are register 0x40C raw is 0x410, masked is 0x414
//     ARM_Timer_IRQ_Raw   = ARM_Timer_Base + 0x10,
//     ARM_Timer_IRQ_Masked   = ARM_Timer_Base + 0x14,

//     ARM_Timer_Reload    = ARM_Timer_Base + 0x18,
//     ARM_Timer_PreDiv    = ARM_Timer_Base + 0x1c,
//     ARM_Timer_Counter   = ARM_Timer_Base + 0x20,
// };

// defined in <interrupts-asm.S>
void disable_interrupts(void);
void enable_interrupts(void);
// from timer.c
extern void interrupt_init(void);
extern void timer_init(uint32_t prescale, uint32_t ncycles);

static void sha256_print(const char *msg, sha256_t sha) {
    output("%s: sha= {\n", msg);
    for(int i = 0; i < 8; i++) 
        output("\t[%d]=%x\n", i, sha.digest[i]);
    output("}\n");
}

// we panic to catch as soon as possible: you could just return
// 0.
static int sha256_cmp(sha256_t sha1, sha256_t sha2, int die_p) {
    for(int i = 0; i < 8; i++)  {
        if(sha1.digest[i] != sha2.digest[i]) {
            if(die_p) 
                panic("sha1.digest[%d] = %x, sha2.digest[%d] = %x\n", 
                    i, sha1.digest[i], i, sha2.digest[i]);
            return 0;
        }
    }
    return 1;
}

static void sha_test(int x, int verbose_p) {
    uint32_t input[16];

    // should set to something more interesting.
    for(int i = 0; i < 8; i++)
        input[i] = i*x;

    let sha_1 = sha256_one_block(input);
    let sha_2 = sha256_one_block(input);

    if(verbose_p) 
        sha256_print("one block", sha_1);

    if(!sha256_cmp(sha_1, sha_2,0))
        panic("sha mismatch\n");

    if(verbose_p)
        output("single sha matched!\n");

}

void notmain(void) {
    enum { N = 1000 };
    output("going to do sha simple test\n");
    for(int i = 0; i < N; i++)
        sha_test(i,0);
    output("done sha simple test\n");
    uint32_t input[16];
    for (int i = 0; i < 8; i++)
        input[i] = i;

    // reference SHA without interrupts
    sha256_t ref = sha256_one_block(input);
    // set up timer interrupts
    // output("about to do timed sha test with interrupts enabled\n");
    uart_flush_tx(); 
    interrupt_init();
    uint32_t prescale = 16;
    uint32_t ncycles = 0x1000; // getting stock in interrupt storm with lower values

    timer_init(prescale, ncycles);
    enable_interrupts();

    uint32_t start = timer_get_usec();
    // uart_flush_tx();
    // iterate long enough.
    for(int i = 0; i < N; i++) {
        sha256_t sha_1 = sha256_one_block(input);
        if(!sha256_cmp(ref, sha_1,0))
            panic("sha mismatch: iter = %d\n", i);
    }
    uint32_t end = timer_get_usec();
    uint32_t tot = end - start;
    unsigned tot_sec  = tot / (1000*1000),
        tot_ms   = (tot / 1000) % 1000,
        tot_usec = tot % 1000;
    output("total execution time: %dsec.%dms.%dusec\n",
        tot_sec, tot_ms, tot_usec);
    
    output("SUCCESS: %d sha's matched\n", N);
    disable_interrupts(); // Global CPU disable

    // 1. Disable timer interrupts in the Interrupt Controller 
    // Use the BITMASK (1 << 0), not the address!
    PUT32(IRQ_Disable_Basic, (1 << 0)); 
    dev_barrier();

    // 2. Disable the timer itself (Bit 7) and its IRQ generation (Bit 5)
    // Setting to 0 stops the clock and the signal 
    PUT32(ARM_Timer_Control, 0);
    dev_barrier();

    // 3. Clear any leftover pending bit [cite: 396]
    PUT32(ARM_Timer_IRQ_Clear, 1);
    dev_barrier();
}
