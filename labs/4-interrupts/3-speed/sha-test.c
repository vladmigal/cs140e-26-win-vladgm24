// take this simple test, make a copy of the timer code.
//  1. compute sha before interrupts on.
//  2. turn interrupts on.
//  3. recompute sha 1000x.
//  4. combines its input so aggressively: very hard to make any
//     mistake and have it pass.  
#include "rpi.h"
#include "sha256-fixed.h"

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
    enum { N = 10 };
    printk("going to do sha simpletest\n");
    for(int i = 0; i < N; i++)
        sha_test(i,0);
    printk("done sha simple test\n");
    uint32_t input[16];
    for (int i = 0; i < 8; i++)
        input[i] = i;

    // reference SHA without interrupts
    sha256_t ref = sha256_one_block(input);
    // set up timer interrupts
    interrupt_init();
    uint32_t prescale = 16;
    uint32_t ncycles = 0x1000; // cpu freezes with lower values
    timer_init(prescale, ncycles);
    printk("gonna enable ints globally!\n");
    enable_interrupts();
    printk("enabled!\n");
    // timed SHA loop: recompute and check vs ref
    uint32_t start = timer_get_usec();
    printk("about to do timed sha test\n");
    // iterate long enough.
    for(int i = 0; i < N; i++) {
        sha256_t sha_1 = sha256_one_block(input);
        if(!sha256_cmp(ref, sha_1,0))
            panic("sha mismatch: iter = %d\n", i);
    }
    uint32_t end = timer_get_usec();
    uint32_t tot = end - start;
    printk("done sha timed test raw result: %d usec\n", tot);
    unsigned tot_sec  = tot / (1000*1000),
        tot_ms   = (tot / 1000) % 1000,
        tot_usec = tot % 1000;
    printk("total execution time: %dsec.%dms.%dusec\n",
        tot_sec, tot_ms, tot_usec);
    
    printk("SUCCESS: %d sha's matched\n", N);
}
