#include "rpi.h"
#include "sw-uart.h"
#include "cycle-count.h"
#include "cycle-util.h"

#include <stdarg.h>

// bit bang the 8-bits <b> to the sw-uart <uart>.
//  - at 115200 baud you can probably just use microseconds,
//    but at faster rates you'd want to use cycles.
//  - libpi/include/cycle-util.h has some helper 
//    that you can use if you want (don't have to).
//
// recall: 
//    - the microseconds to write each bit (0 or 1) is in 
//      <uart->usec_per_bit>
//    - the cycles to write each bit (0 or 1) is in 
//      <uart->cycle_per_bit>
//    - <cycle_cnt_read()> counts cycles
//    - <timer_get_usec()> counts microseconds.
void sw_uart_put8(sw_uart_t *uart, uint8_t b) {
    // use local variables to minimize any loads or stores
    int tx = uart->tx;
    uint32_t n = uart->cycle_per_bit,
             u = n,
             s = cycle_cnt_read();
    // use write_cyc_until(pin, v, start, ncycles) helper
    // write in little endian order
    s = write_cyc_until(tx, 0, s, n);
    for (int i = 0; i < 8; i++) {
        unsigned bit = (b >> i) & 1; // LSB first
        s = write_cyc_until(tx, bit, s, n);
    }
    s = write_cyc_until(tx, 1, s, n);
}

// optional: do receive.
//      EASY BUG: if you are reading input, but you do not get here in 
//      time it will disappear.
int sw_uart_get8_timeout(sw_uart_t *uart, uint32_t timeout_usec) {
    unsigned rx = uart->rx;

    // right away (used to be return never).
    while(!wait_until_usec(rx, 0, timeout_usec))
        return -1;

    uint32_t n = uart->cycle_per_bit;
    uint32_t s = cycle_cnt_read();

    // jump to the middle of the start bit, then 
    // jump one full bit forward to the middle of the first data bit.
    // BCM2835 manual notes that inputs are synchronized and take 2 clock cycles to process
    s += n + (n/2);

    uint8_t b = 0;
    for (int i = 0; i < 8; i++) {
        // wait until the middle of the bit period
        delay_ncycles(s,n + (n/2));
        // read the bit and shift it into place in little endian
        b |= (gpio_read(rx) << i);
        // move baseline to the middle of the next bit
        s += n;
    }

    // wait for the middle of the stop bit (must be 1)
    delay_ncycles(s,n + (n/2));
    if (gpio_read(rx) == 0) {
        // stop bit should be 1
        return -1; 
    }

    return b;

}

// finish implementing this routine.  
sw_uart_t sw_uart_init_helper(unsigned tx, unsigned rx,
        unsigned baud, 
        unsigned cyc_per_bit,
        unsigned usec_per_bit) 
{
    // remedial sanity checking
    assert(tx && tx<31);
    assert(rx && rx<31);
    assert(cyc_per_bit && cyc_per_bit > usec_per_bit);
    assert(usec_per_bit);

    // basic sanity checking.  if this fails lmk
    unsigned mhz = 700 * 1000 * 1000;
    unsigned derived = cyc_per_bit * baud;
    if(! ((mhz - baud) <= derived && derived <= (mhz + baud)) )
        panic("too much diff: cyc_per_bit = %d * baud = %d\n", 
            cyc_per_bit, cyc_per_bit * baud);

    // make sure you set TX to its correct default!
    // Setup the given GPIO pins as input (RX) and output (TX).
    gpio_set_input(rx);
    gpio_set_output(tx);
    // make sure the TX line has its correct default value.
    gpio_write(tx, 1);

    return (sw_uart_t) { 
            .tx = tx, 
            .rx = rx, 
            .baud = baud, 
            .cycle_per_bit = cyc_per_bit ,
            .usec_per_bit = usec_per_bit 
    };
}
