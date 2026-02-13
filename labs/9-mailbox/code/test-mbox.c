#include "rpi.h"
#include "mbox.h"
#include "sha256-fixed.h"

uint32_t rpi_temp_get(void) ;

#include "cycle-count.h"

enum { N_OPS = 10000 };
// enum { GPIO_BASE = 0x20200000, GPIO_LEV0 = GPIO_BASE + 0x34, GPIO_SET0 = GPIO_BASE + 0x1C };

// found this in my lab2 code 
enum {
    GPIO_BASE = 0x20200000,
    GPIO_SET0  = (GPIO_BASE + 0x1C),
    GPIO_LEV0  = (GPIO_BASE + 0x34)
    //  values from BCM2835!>
};

// compute cycles per second using
//  - cycle_cnt_read();
//  - timer_get_usec();
unsigned cyc_per_sec(void) {
    uint64_t t0_cycles = cycle_cnt_read();
    unsigned t0_usec  = timer_get_usec();
    // wait 100 ms to reduce measurement noise
    unsigned wait_usec = 100000; // 100 ms
    while (timer_get_usec() - t0_usec < wait_usec)
        ; // busy wait
    uint64_t t1_cycles = cycle_cnt_read();
    unsigned t1_usec  = timer_get_usec();
    uint64_t delta_cycles = t1_cycles - t0_cycles;
    unsigned delta_usec = t1_usec - t0_usec;
    // cycles per second = (cycles / microseconds) * 1_000_000
    unsigned cps = (delta_cycles / delta_usec) * 1000000;

    return cps;
}

// time N memory writes (put32), return usec I copied the pattern measure_put32 from measure.c :) 
static unsigned mem_wr_usec(unsigned n) {
    volatile uint32_t x;
    unsigned s = timer_get_usec();
    for (unsigned i = 0; i < n; i++)
        put32(&x, 0);
    return timer_get_usec() - s;
}

// time N memory reads (get32), return usec I copied the pattern measure_get32 from measure.c :) 
static unsigned mem_rd_usec(unsigned n) {
    volatile uint32_t x = 0;
    unsigned s = timer_get_usec();
    for (unsigned i = 0; i < n; i++)
        (void)get32(&x);
    return timer_get_usec() - s;
}

// time N memory write-then-read (put32 + get32), not sure, ask TA
// static unsigned mem_wr_rd_usec(unsigned n) {
//     volatile uint32_t x;
//     unsigned s = timer_get_usec();
//     for (unsigned i = 0; i < n; i++) {
//         put32(&x, 4);
//         (void)get32(&x);
//     }
//     return timer_get_usec() - s;
// }

// Time N GPIO reads (GPIO_LEV0)
static unsigned gpio_rd_usec(unsigned n) {
    unsigned s = timer_get_usec();
    for (unsigned i = 0; i < n; i++)
        GET32(GPIO_LEV0);
    return timer_get_usec() - s;
}

// Time N GPIO writes (no-op to SET0)
static unsigned gpio_wr_usec(unsigned n) {
    unsigned s = timer_get_usec();
    for (unsigned i = 0; i < n; i++)
        PUT32(GPIO_SET0, 0);
    return timer_get_usec() - s;
}
// Aditya told me to read and write to array 1k times
static void measure_throughput(const char *label) {
    unsigned u;
    u = mem_wr_usec(N_OPS);
    output("  %s: mem write %u times = %u usec (%u ns/op)\n", label, N_OPS, u, (u * 1000) / N_OPS);
    u = mem_rd_usec(N_OPS);
    output("  %s: read mem %u times  = %u usec (%u ns/op)\n", label, N_OPS, u, (u * 1000) / N_OPS);
    // u = mem_wr_rd_usec(N_OPS);
    // output("  %s: w/r mem %u times   = %u usec (%u ns/op)\n", label, N_OPS, u, (u * 1000) / N_OPS);
    u = gpio_wr_usec(N_OPS);
    output("  %s: GPIO write %u times = %u usec (%u ns/op)\n", label, N_OPS, u, (u * 1000) / N_OPS);
    u = gpio_rd_usec(N_OPS);
    output("  %s: read GPIO %u times  = %u usec (%u ns/op)\n", label, N_OPS, u, (u * 1000) / N_OPS);
}

// SHA correctness: run SHA many times and compare to reference to detect bit corruption from overclock
// copied from lab-4-interrupts/3-speed/sha-test.c :) 
static void run_sha_correctness_check(void) {
    enum { N_SHA = 500 };
    uint32_t input[16];
    for (int i = 0; i < 8; i++)
        input[i] = i;
    sha256_t ref = sha256_one_block(input);
    for (int i = 0; i < N_SHA; i++) {
        sha256_t sha = sha256_one_block(input);
        for (int j = 0; j < 8; j++)
            if (sha.digest[j] != ref.digest[j])
                panic("SHA mismatch at iter %d digest[%d]: got %x expected %x (overclock corruption?)\n", i, j, sha.digest[j], ref.digest[j]);
    }
    output("SHA correctness: %d hashes matched (no corruption detected)\n", N_SHA);
}

// https://github.com/raspberrypi/firmware/wiki/Mailbox-property-interface
enum {
    UART_CLOCK_ID = 0x00000002,
    ARM_CLOCK_ID = 0x00000003,
    CORE_CLOCK_ID = 0x00000004
}; 


void notmain(void) { 
    output("mailbox serial number = %llx\n", rpi_get_serialnum());

    output("mailbox revision number = %x\n", rpi_get_revision());
    output("mailbox model number = %x\n", rpi_get_model());

    uint32_t size = rpi_get_memsize();
    output("mailbox physical mem: size=%d (%dMB)\n", 
            size, 
            size/(1024*1024));

    // print as fahrenheit
    unsigned x = rpi_temp_get();

    // convert <x> to C and F
    unsigned C = 0, F = 0;
    C = x/1000; // spec says thousands of celsius
    F = C*9/5 + 32;
    output("mailbox temp = %x, C=%d F=%d\n", x, C, F);  

    // measure cycles/sec and throughput before and after each overclock
    cycle_cnt_init();
    output("cycles/sec (baseline) = %u\n", cyc_per_sec());
    output("Throughput (baseline):\n");
    measure_throughput("baseline");

    // get the current clock rate for the ARM core, then overclock
     uint32_t current_hz = rpi_clock_curhz_get(ARM_CLOCK_ID);
     output("current ARM core clock rate = %u Hz\n", current_hz);
     // overlcock by getting max
     uint32_t new_hz = rpi_clock_maxhz_get(ARM_CLOCK_ID) - 100000000; // 100 MHz below max
     output("max ARM core clock rate = %u Hz\n", new_hz);
     rpi_clock_hz_set(ARM_CLOCK_ID, new_hz);
     uint32_t final_hz = rpi_clock_curhz_get(ARM_CLOCK_ID);
     uint32_t measured_hz = rpi_clock_realhz_get(ARM_CLOCK_ID);
     output("final measured ARM core clock rate = %u Hz\n", measured_hz);
     output("cycles/sec (after ARM overclock) = %u\n", cyc_per_sec());
     output("Throughput (after ARM overclock):\n");
     measure_throughput("after ARM");

     // repeat for UART clock
     current_hz = rpi_clock_curhz_get(UART_CLOCK_ID);
     output("current UART clock rate = %u Hz\n", current_hz);
     new_hz = rpi_clock_maxhz_get(UART_CLOCK_ID) - 10000000; // 10 MHz below max
     output("max UART clock rate = %u Hz\n", new_hz);
     rpi_clock_hz_set(UART_CLOCK_ID, new_hz);
    //  final_hz = rpi_clock_curhz_get(UART_CLOCK_ID);
     measured_hz = rpi_clock_realhz_get(UART_CLOCK_ID);
     output("final measured UART clock rate = %u Hz\n", measured_hz);
     output("cycles/sec (after UART overclock) = %u\n", cyc_per_sec());
     output("Throughput (after UART overclock):\n");
     measure_throughput("after UART");

     // repeat for CORE clock
     current_hz = rpi_clock_curhz_get(CORE_CLOCK_ID);
     output("current CORE clock rate = %u Hz\n", current_hz);
     new_hz = rpi_clock_maxhz_get(CORE_CLOCK_ID) - 10000000; // 10 MHz below max
     output("max CORE clock rate = %u Hz\n", new_hz);
     rpi_clock_hz_set(CORE_CLOCK_ID, new_hz);
    //  final_hz = rpi_clock_curhz_get(CORE_CLOCK_ID);
     measured_hz = rpi_clock_realhz_get(CORE_CLOCK_ID);
     output("final measured CORE clock rate = %u Hz\n", measured_hz);
     output("cycles/sec (after CORE overclock) = %u\n", cyc_per_sec());
     output("Throughput (after CORE overclock):\n");
     measure_throughput("after CORE");

     // Check for bit corruption from overclock (SHA must match reference)
     run_sha_correctness_check();
}