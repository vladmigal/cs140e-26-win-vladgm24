#include "net.h"
#include "rpi-thread.h"
#include "rpi-interrupts.h"

// 1. The ENC28J60's INT pin is wired to GPIO 6 — it
//    pulls low when a packet arrives, triggering our ISR
#define ENC_INT_PIN 6

// 2. Volatile flag set by the interrupt handler to tell
//    the network thread that packets are waiting
static volatile int pkt_pending = 0;

// 3. Interrupt handler — fires when the ENC28J60 pulls
//    INT low to signal a received packet
void interrupt_vector(unsigned pc) {
    if(gpio_event_detected(ENC_INT_PIN)) {
        gpio_event_clear(ENC_INT_PIN);
        pkt_pending = 1;
    }
}

// 4. Network thread — runs as a separate thread and
//    drains all pending packets when the ISR sets the flag
void net_thread(void *arg) {
    net_t *net = (net_t *)arg;
    while(1) {
        if(pkt_pending) {
            pkt_pending = 0;
            while(enc_rcr(EPKTCNT) > 0)
                net_poll(net);
        }
        rpi_yield();
    }
}

// 5. Set up interrupt-driven networking: configure GPIO
//    for the ENC's INT pin, enable packet interrupts, fork thread
void int_net_init(net_t *net) {
    gpio_set_input(ENC_INT_PIN);
    gpio_set_pullup(ENC_INT_PIN);

    interrupt_init();
    gpio_int_falling_edge(ENC_INT_PIN);

    enc_bfs(EIE, EIE_INTIE | EIE_PKTIE);

    enable_interrupts();

    rpi_fork(net_thread, net);
}