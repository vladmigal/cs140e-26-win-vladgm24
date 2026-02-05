// engler, cs140 put your gpio-int implementations in here.
#include "rpi.h"

// in libpi/include: has useful enums.
#include "rpi-interrupts.h"

// returns 1 if there is currently a GPIO_INT0 interrupt, 
// 0 otherwise.
//
// note: we can only get interrupts for <GPIO_INT0> since the
// (the other pins are inaccessible for external devices).

enum {
    GPEDS0 = 0x20200040,
};

// define IRQ_PENDING_2 0x2000B208

int gpio_has_interrupt(void) {
    // todo("implement: is there a GPIO_INT0 interrupt?\n");
    dev_barrier();
    // read the IRQ Pending 2 register
    uint32_t pending = GET32(0x2000B208);
    dev_barrier();
    // return 1 if bit 17 is set, 0 otherwise
    return (pending >> (GPIO_INT0-32)) & 1;
}

// p97 set to detect rising edge (0->1) on <pin>.
// as the broadcom doc states, it  detects by sampling based on the clock.
// it looks for "011" (low, hi, hi) to suppress noise.  i.e., its triggered only
// *after* a 1 reading has been sampled twice, so there will be delay.
// if you want lower latency, you should us async rising edge (p99)
//
// also have to enable GPIO interrupts at all in <IRQ_Enable_2>
void gpio_int_rising_edge(unsigned pin) {
    if(pin>=32) // no need for modulo logic, etc. 
        return;
    dev_barrier();
    // pin rising address
    OR32(0x2020004C,1u << pin); 
    dev_barrier();
    // enable IRQ address
    PUT32(0x2000B214, 1u << ( GPIO_INT0 - 32));  
    dev_barrier(); 
    // todo("implement: detect rising edge\n");
}

// p98: detect falling edge (1->0).  sampled using the system clock.  
// similarly to rising edge detection, it suppresses noise by looking for
// "100" --- i.e., is triggered after two readings of "0" and so the 
// interrupt is delayed two clock cycles.   if you want  lower latency,
// you should use async falling edge. (p99)
//
// also have to enable GPIO interrupts at all in <IRQ_Enable_2>
void gpio_int_falling_edge(unsigned pin) {
    if(pin>=32)
        return;
    // todo("implement: detect falling edge\n");
    dev_barrier();
    OR32(0x20200058, 1u << pin); 
    dev_barrier();
    // enable IRQ addres 
    PUT32(0x2000B214, 1u << ( GPIO_INT0 - 32));
    dev_barrier();
}

// p96: a 1<<pin is set in EVENT_DETECT if <pin> triggered an interrupt.
// if you configure multiple events to lead to interrupts, you will have to 
// read the pin to determine which caused it.
int gpio_event_detected(unsigned pin) {
    if(pin>=32)
        return 0;
    dev_barrier();
    uint32_t v = GET32(GPEDS0); 
    uint32_t return_val = (v >> pin) & 1;
    dev_barrier();
    return return_val;
}

// p96: have to write a 1 to the pin to clear the event.
void gpio_event_clear(unsigned pin) {
    if(pin>=32)
        return;
    dev_barrier();
    PUT32(GPEDS0, 1u << pin); // write a 1 to the bit to clear  
    dev_barrier();
}
