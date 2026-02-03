// simple mini-uart driver: implement every routine 
// with a <todo>.
//
// NOTE: 
//  - from broadcom: if you are writing to different 
//    devices you MUST use a dev_barrier().   
//  - its not always clear when X and Y are different
//    devices.
//  - pay attenton for errata!   there are some serious
//    ones here.  if you have a week free you'd learn 
//    alot figuring out what these are (esp hard given
//    the lack of printing) but you'd learn alot, and
//    definitely have new-found respect to the pioneers
//    that worked out the bcm eratta.
//
// historically a problem with writing UART code for
// this class (and for human history) is that when 
// things go wrong you can't print since doing so uses
// uart.  thus, debugging is very old school circa
// 1950s, which modern brains arne't built for out of
// the box.   you have two options:
//  1. think hard.  we recommend this.
//  2. use the included bit-banging sw uart routine
//     to print.   this makes things much easier.
//     but if you do make sure you delete it at the 
//     end, otherwise your GPIO will be in a bad state.
//
// in either case, in the next part of the lab you'll
// implement bit-banged UART yourself.
#include "rpi.h"
#include "bit-support.h"
// section 2 of the ARM peripherals (use bus addr. instead of physical addr) 
enum { 
    AUX_IRR = 0x20215000,
    AUX_ENABLES = 0x20215004,
    AUX_MU_IO_REG       = 0x20215040,
    AUX_MU_IER_REG      = 0x20215044,
    AUX_MU_IIR_REG      = 0x20215048,
    AUX_MU_LCR_REG      = 0x2021504C,
    AUX_MU_MCR_REG      = 0x20215050,
    AUX_MU_LSR_REG      = 0x20215054,
    AUX_MU_MSR_REG      = 0x20215058,
    AUX_MU_SCRATCH      = 0x2021505C,
    AUX_MU_CNTL_REG     = 0x20215060,
    AUX_MU_STAT_REG     = 0x20215064,
    AUX_MU_BAUD_REG     = 0x20215068,
    // GPIO_BASE = 0x20200000,
    // gpio_set0  = (GPIO_BASE + 0x1C),
    // gpio_clr0  = (GPIO_BASE + 0x28),
    // gpio_lev0  = (GPIO_BASE + 0x34)

  
};

static unsigned bit_clear(unsigned val, unsigned start, unsigned end) {
    // create mask: set bits from start to end, then invert
    unsigned mask = ((1U << (end - start + 1)) - 1) << start;
    return val & ~mask;
}

// change "1" to "0" if you want to comment out
// the entire block.
#if 1
//*****************************************************
// We provide a bit-banged version of UART for debugging
// your UART code.  delete when done!
//
// NOTE: if you call <emergency_printk>, it takes 
// over the UART GPIO pins (14,15). Thus, your UART 
// GPIO initialization will get destroyed.  Do not 
// forget!   

// header in <libpi/include/sw-uart.h>
#include "sw-uart.h"
static sw_uart_t sw_uart;

// a sw-uart putc implementation.
static int sw_uart_putc(int chr) {
    sw_uart_put8(&sw_uart,chr);
    return chr;
}

// call this routine to print stuff. 
//
// note the function pointer hack: after you call it 
// once can call the regular printk etc.
__attribute__((noreturn)) 
static void emergency_printk(const char *fmt, ...)  {
    // we forcibly initialize in case the 
    // GPIO got reset. this will setup 
    // gpio 14,15 for sw-uart.
    sw_uart = sw_uart_default();

    // all libpi output is via a <putc>
    // function pointer: this installs ours
    // instead of the default
    rpi_putchar_set(sw_uart_putc);

    // do print
    va_list args;
    va_start(args, fmt);
    vprintk(fmt, args);
    va_end(args);

    // at this point UART is all messed up b/c we took it over
    // so just reboot.   we've set the putchar so this will work
    clean_reboot();
}

#undef todo
#define todo(msg) do {                          \
    emergency_printk("%s:%d:%s\nDONE!!!\n",     \
            __FUNCTION__,__LINE__,msg);         \
} while(0)

// END of the bit bang code.
#endif


//*****************************************************
// the rest you should implement.

// called first to setup uart to 8n1 115200  baud,
// no interrupts.
//  - you will need memory barriers, use <dev_barrier()>
//
//  later: should add an init that takes a baud rate.

// approach

    // 1 You need to turn on the UART in AUX. Make sure you read-modify-write --- don't kill the SPIm enables.
    // 2 Immediately disable tx/rx (you don't want to send garbage).
    // 3 Figure out which registers you can ignore (e.g., IO, p 11). Many devices have many registers you can skip.
    // 4 Find and clear all parts of its state (e.g., FIFO queues) since we are not absolutely positive they do not hold garbage. Disable interrupts.
    // 5 Configure: 115200 Baud, 8 bits, 1 start bit, 1 stop bit. No flow control.
    // 6 Enable tx/rx. It should be working!

void uart_init(void) {
    // todo("start here\n");
    //  Before starting, it should explicitly disable the UART in
    //  case it was already running (since we bootloader, it will be).
    // note hopping aux_enables to other reg is a device change: need barrier
    dev_barrier();
    // GPIO pins should be set up first before enabling the UART according to peripheral doc
    // enable tx/rx
    gpio_set_function(14, GPIO_FUNC_ALT5); // GPIO14 = TXD1 page 104 of the ARM peripheral ERRATA should say TXD1 but says TXD0
    gpio_set_function(15, GPIO_FUNC_ALT5); // GPIO15 = RXD1 page 104 of the ARM peripheral ERRATA should say RXD1 but says RXD0
    dev_barrier();

    // dev_barrier();
    // read, modify, write AUX_ENABLES 
    unsigned val = GET32(AUX_ENABLES);
    val = bit_set(val, 0); // set bit 0 to 1 to enable mini UART
    PUT32(AUX_ENABLES, val); 
    dev_barrier();
    // dev_barrier();
    // disable tx/rx (rmw)
    // unsigned cntl = GET32(AUX_MU_CNTL_REG);
    // cntl = bit_clear(cntl, 0, 1); // clear bits 0 and 1 to disable tx/rx
    // PUT32(AUX_MU_CNTL_REG, cntl);
    // prof does a straight write of 0 to disable both
    PUT32(AUX_MU_CNTL_REG, 0);

     // NOTE: for cross-checking: make sure write UART 
    // addresses in order

    // AUX_MU_IER_REG: disable interrupts 
    // note errata: bits 0 and 1 are R/W not R! 
    PUT32(AUX_MU_IER_REG, 0);

    // AUX_MU_IIR_REG: FIFO control 
    // unsigned FIFO_clear_bit = GET32(AUX_MU_IIR_REG);
    // // write bits 1:2 to 0
    // // bit_clear(FIFO_clear_bit, 1, 2); // clear bits 1 and 2 to disable FIFO
    // FIFO_clear_bit = bit_set(FIFO_clear_bit, 1); // set bit 1 to 1 to clear RX FIFO
    // FIFO_clear_bit = bit_set(FIFO_clear_bit, 2); // set bit 2 to 1 to clear TX FIFO

    PUT32(AUX_MU_IIR_REG, 0x6);
    PUT32(AUX_MU_LCR_REG, 0x03); // set bits 1:0 to 11 for 8-bit mode, watch errata!!
    PUT32(AUX_MU_MCR_REG, 0);    // Clear modem control


    // configure: 115200 Baud, 8 bits, 1 start bit, 1 stop bit. No flow control.
    // baud rate = system_clock_freq / (8 * (baud_reg +1))
    // unsigned baudrate = 115200;
    // unsigned system_clock_freq = 250000000; // 250 MHz
    // unsigned baudrate_reg = system_clock_freq / (8 * baudrate) - 1; 270 

    PUT32(AUX_MU_BAUD_REG, 270);

    // unsigned cntl_enable = GET32(AUX_MU_CNTL_REG);
    // cntl_enable = bit_set(cntl_enable, 0); // set bit 0 to 1 to enable tx
    // cntl_enable = bit_set(cntl_enable, 1); // set bit 1 to 1 to enable rx
    PUT32(AUX_MU_CNTL_REG, 0x3);
    // PUT32(AUX_MU_CNTL_REG, cntl_enable);

    dev_barrier();
}

// disable the uart: make sure all bytes have been
// 
void uart_disable(void) {
    dev_barrier();
    // read, modify, write AUX_ENABLES 
    unsigned val = GET32(AUX_ENABLES);
    bit_clear(val, 0, 0); // clear bit 0 to disable mini UART
    PUT32(AUX_ENABLES, val);
    dev_barrier();
}

// returns one byte from the RX (input) hardware
// FIFO.  if FIFO is empty, blocks until there is 
// at least one byte.
int uart_get8(void) {
    dev_barrier();
    // wait until at least one byte in RX FIFO
    while(!uart_has_data()){
        rpi_wait();
    }
    unsigned result = GET32(AUX_MU_IO_REG) & 0xFF; 
    dev_barrier();
    // read from RX FIFO
    return result; // mask to get only the lowest 8 bits
}

// returns 1 if the hardware TX (output) FIFO has room
// for at least one byte.  returns 0 otherwise.
// assume this helper is only called by uart_put8 for memory safety
int uart_can_put8(void) {
    // diffrence in reading bit 8 vs bit 1 of AUX_MU_STAT_REG 
    // check if TX FIFO is not full by reading bit 8 of AUX_MU_STAT_REG
    // unsigned status = GET32(AUX_MU_STAT_REG);
    // return (status & 0x200) ? 1 : 0; // check bit 8 (TX FIFO not full)
    // Read AUX_MU_STAT_REG (0x7E21 5064 / 0x20215064) [cite: 302]
    unsigned status = GET32(AUX_MU_STAT_REG);
    // Check bit 1: "Space available" 
    // 1 = FIFO can accept at least one more symbol
    // 0 = FIFO is full
    return (status & (1 << 1)) ? 1 : 0;
}

// put one byte on the TX FIFO, if necessary, waits
// until the FIFO has space.
int uart_put8(uint8_t c) {
    // TODO: implement this!
    dev_barrier();
    while(!uart_can_put8())
        rpi_wait();
    PUT32(AUX_MU_IO_REG, c);
    dev_barrier();
    return 1;
}

// returns:
//  - 1 if at least one byte on the hardware RX FIFO.
//  - 0 otherwise
int uart_has_data(void) {
    // TODO: implement this!
    unsigned status = GET32(AUX_MU_STAT_REG);
    if (status & 0x01) // check bit 0 (RX FIFO not empty)
        return 1;
    return 0;
}

// returns:
//  -1 if no data on the RX FIFO.
//  otherwise reads a byte and returns it.
int uart_get8_async(void) { 
    if(!uart_has_data())
        return -1;
    return uart_get8();
}

// returns:
//  - 1 if TX FIFO empty AND idle.
//  - 0 if not empty.
int uart_tx_is_empty(void) {
    // TODO: implement this!
    unsigned status = GET32(AUX_MU_LSR_REG);
    if ((status & 0x40)) // check bit 6 (TX FIFO empty and transmitter idle)
        return 1;
    return 0;
}

// return only when the TX FIFO is empty AND the
// TX transmitter is idle.  
//
// used when rebooting or turning off the UART to
// make sure that any output has been completely 
// transmitted.  otherwise can get truncated 
// if reboot happens before all bytes have been
// received.
void uart_flush_tx(void) {
    while(!uart_tx_is_empty())
        rpi_wait();
}
