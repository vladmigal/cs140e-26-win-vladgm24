/*
 * engler, cs140e: simple tests to check that you are handling rising and falling
 * edge interrupts correctly.
 *
 * NOTE: make sure you connect your GPIO 20 to your GPIO 21 (i.e., have it "loopback")
 */
#include "rpi.h"
#include "rpi-inline-asm.h"
#include "rpi-interrupts.h"
#include "sw-uart.h"
#include "cycle-count.h"

// interrupt record uint32_t array store pairs of
//   [cycle count, previous pin value]
enum { MAX_EVENTS = 1024 };
static uint32_t event_buf[MAX_EVENTS];
static volatile unsigned event_idx;

enum { out_pin = 21, in_pin = 20 };
static volatile unsigned n_rising_edge, n_falling_edge;

// similar to our timer interrupt vector but for GPIO.
// can tune significantly!
void interrupt_vector(unsigned pc) {
    // 1. compute the cycles since the last event and push32 in the queue
    // 2. push the previous pin value in the circular queue (so if was
    //    falling edge: previous must have been a 1).
    //
    // notes:
    //  - make sure you clear the GPIO event!
    //  - using the circular buffer is pretty slow. should tune this.
    //    easy way is to use a uint32_t array where the counter is volatile.
    unsigned s = cycle_cnt_read();

    dev_barrier();

    if(gpio_has_interrupt() && gpio_event_detected(in_pin)) {
        unsigned cur = gpio_read(in_pin);
        unsigned prev = !cur;

        if(event_idx + 2 <= MAX_EVENTS) {
            event_buf[event_idx++] = s;
            event_buf[event_idx++] = prev;
        }

        gpio_event_clear(in_pin);
    }

    dev_barrier();
}

void notmain() {
    // libpi/include/rpi-interrupt.h: initialize
    // default vectors.
    interrupt_init();

    // enable icache and branch target buffer (predict)
    caches_enable();

    // use pin 20 for tx, 21 for rx
    sw_uart_t u = sw_uart_init(out_pin,in_pin, 115200);

    gpio_int_rising_edge(in_pin);
    gpio_int_falling_edge(in_pin);
    gpio_event_clear(in_pin);

    // enable interrupts.
    uint32_t cpsr = cpsr_int_enable();

    assert(gpio_read(in_pin) == 1);

    // starter code.
    // make sure this works first, then try to measure the overheads.
    delay_ms(100);

    output("expect each read to take around %d cycles\n", 
                u.cycle_per_bit);

    // this will cause transitions every time, so you can compare times.
    for(int l = 0; l < 2; l++) {
        event_idx = 0;

        // note: uart start bit = 0, stop bit = 1;
        uint32_t b = 0b01010101;
        sw_uart_put8(&u, b);
        delay_ms(100);
        printk("nevent=%d\n", event_idx / 2);

        if(event_idx == 0)
            panic("event buffer is empty?\n");

        // subtract the first reading to get the difference.
        uint32_t last = event_buf[0];
        unsigned nbit = 0;
        for(unsigned i = 2; i + 1 < event_idx; i += 2) {
            unsigned ncycles = event_buf[i];
            unsigned v = event_buf[i + 1];
            printk("\tnbit=%d: v=%d, cyc=%d\n",
                    nbit, v, ncycles - last);
            last = ncycles;
            nbit++;
        }
    }
    trace("SUCCESS!\n");
}
