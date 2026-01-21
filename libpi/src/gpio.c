/*
 * Implement the following routines to set GPIO pins to input or 
 * output, and to read (input) and write (output) them.
 *  1. DO NOT USE loads and stores directly: only use GET32 and 
 *    PUT32 to read and write memory.  See <start.S> for thier
 *    definitions.
 *  2. DO USE the minimum number of such calls.
 * (Both of these matter for the next lab.)
 *
 * See <rpi.h> in this directory for the definitions.
 *  - we use <gpio_panic> to try to catch errors.  For lab 2
 *    it only infinite loops since we don't have <printk>
 */
#include "rpi.h"

// See broadcomm documents for magic addresses and magic values.
//
// If you pass addresses as:
//  - pointers use put32/get32.
//  - integers: use PUT32/GET32.
//  semantics are the same.
enum {
    // Max gpio pin number.
    GPIO_MAX_PIN = 53,

    GPIO_BASE = 0x20200000,
    gpio_set0  = (GPIO_BASE + 0x1C),
    gpio_clr0  = (GPIO_BASE + 0x28),
    gpio_lev0  = (GPIO_BASE + 0x34)

    // <you will need other values from BCM2835!>
};

//
// Part 1 implement gpio_set_on, gpio_set_off, gpio_set_output
//

// clear bits from <start> to <end> (inclusive) in <val>
static unsigned bit_clear(unsigned val, unsigned start, unsigned end) {
    // create mask: set bits from start to end, then invert
    unsigned mask = ((1U << (end - start + 1)) - 1) << start;
    return val & ~mask;
}

// set <pin> to be an output pin.
//
// NOTE: fsel0, fsel1, fsel2 are contiguous in memory, so you
// can (and should) use ptr calculations versus if-statements!
void gpio_set_output(unsigned pin) {
    if(pin > GPIO_MAX_PIN)
        gpio_panic("illegal pin=%d\n", pin);
    // enum { GPFSEL0  = 0x20200000 };
    // // mapping from page 90 
    // unsigned jump = pin / 10;
    // unsigned offset = pin % 10;
    // unsigned addr = GPFSEL0 + (jump * sizeof(unsigned));

    // unsigned bit_pos = offset * 3;
    // clear the 3 bits for this pin, then set to output mode (0b001)
    // PUT32(addr, bit_clear(GET32(addr), bit_pos, bit_pos + 2) | (0b001 << bit_pos));
    gpio_set_function(pin, GPIO_FUNC_OUTPUT);
}

// Set GPIO <pin> = on.
// this is write only: no read-modify-write!
void gpio_set_on(unsigned pin) {
    if(pin > GPIO_MAX_PIN)
        gpio_panic("illegal pin=%d\n", pin);
    // Implement this. 
    // NOTE: 
    //  - If you want to be slick, you can exploit the fact that 
    //    SET0/SET1 are contiguous in memory.
    // Pins 0-31 go to SET0, pins 32-53 go to SET1 (SET0 + 4 bytes)
    unsigned jump = pin / 32;
    unsigned bit_pos = pin % 32;
    unsigned addr = gpio_set0 + (jump * sizeof(unsigned));
    
    // Write 1 to the bit position to set the pin on
    PUT32(addr, 1U << bit_pos);
}

// Set GPIO <pin> = off
// this is write only: no read-modify-write!
void gpio_set_off(unsigned pin) {
    if(pin > GPIO_MAX_PIN)
        gpio_panic("illegal pin=%d\n", pin);

    // Implement this. 
    // NOTE: 
    //  - If you want to be slick, you can exploit the fact that 
    //    CLR0/CLR1 are contiguous in memory.
    unsigned jump = pin / 32;
    unsigned bit_pos = pin % 32;
    unsigned addr = gpio_clr0 + (jump * sizeof(unsigned));
    
    // write 1 to the bit position to set the pin off
    PUT32(addr, 1U << bit_pos);
}

// Set <pin> to <v> (v \in {0,1})
void gpio_write(unsigned pin, unsigned v) {
    // Missing in original implementation
    if(pin > GPIO_MAX_PIN)
        gpio_panic("illegal pin=%d\n", pin);
    if(v)
        gpio_set_on(pin);
    else
        gpio_set_off(pin);
}

//
// Part 2: implement gpio_set_input and gpio_read
//

// set <pin> = input.
void gpio_set_input(unsigned pin) {
    if(pin > GPIO_MAX_PIN)
        gpio_panic("illegal pin=%d\n", pin);

    // Implement.
    // enum { GPFSEL0  = 0x20200000 };
    // // mapping from page 90 
    // unsigned jump = pin / 10;
    // unsigned offset = pin % 10;
    // unsigned addr = GPFSEL0 + (jump * sizeof(unsigned));

    // unsigned bit_pos = offset * 3;
    // clear the 3 bits for this pin, then set to input mode (0b000)
    // PUT32(addr, bit_clear(GET32(addr), bit_pos, bit_pos + 2) | (0b000 << bit_pos));
    gpio_set_function(pin, GPIO_FUNC_INPUT);
}

// Return 1 if <pin> is on, 0 if not.
int gpio_read(unsigned pin) {
    if(pin > GPIO_MAX_PIN)
        gpio_panic("illegal pin=%d\n", pin);
    unsigned jump = pin / 32;
    unsigned bit_pos = pin % 32;
    unsigned addr = gpio_lev0 + (jump * sizeof(unsigned));
    
    // read the register and extract the bit for this pin
    unsigned value = GET32(addr);
    return (value >> bit_pos) & 1U;
}

// set GPIO function for <pin> (input, output, alt...).
// settings for other pins should be unchanged.
 void gpio_set_function(unsigned pin, gpio_func_t func) {
        if(pin > GPIO_MAX_PIN)
            gpio_panic("illegal pin=%d\n", pin);
        if((func & 0b111) != func)
            gpio_panic("illegal func=%x\n", func); 
        // mapping from page 90 
        unsigned jump = pin / 10;
        unsigned offset = pin % 10;
        unsigned addr = GPIO_BASE + (jump * sizeof(unsigned));

        unsigned bit_pos = offset * 3;
        // clear the 3 bits for this pin, then set to desired function 
        PUT32(addr, bit_clear(GET32(addr), bit_pos, bit_pos + 2) | (func << bit_pos));
}
