// 1. Multi-thread test: ping + LED blink running as
//    separate threads to prove concurrent operation
#include "rpi.h"
#include "net.h"
#include "rpi-thread.h"

void int_net_init(net_t *net);

#define LED_PIN 20

// 2. Blink thread — toggles an LED every 500ms to
//    visually confirm threading works alongside networking
void blink_thread(void *arg) {
    gpio_set_output(LED_PIN);
    unsigned on = 0;
    while(1) {
        uint32_t start = timer_get_usec();
        while(timer_get_usec() - start < 500000)
            rpi_yield();
        on = !on;
        if(on) gpio_set_on(LED_PIN);
        else   gpio_set_off(LED_PIN);
    }
}

void notmain(void) {
    uart_init();
    printk("test-multithread: starting\n");

    uint8_t mac[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02};
    uint8_t ip[4]  = {192, 168, 68, 200}; // depends on subnet
    uint8_t leds = 0;

    net_t net;
    net_init(&net, mac, ip, leds);

    // 3. Fork the blink thread, then set up interrupt-driven
    //    networking which forks the network thread
    rpi_fork(blink_thread, 0);
    int_net_init(&net);

    printk("test-multithread: listening on %d.%d.%d.%d\n",
        ip[0], ip[1], ip[2], ip[3]);
    rpi_thread_start();

    printk("test-multithread: done\n");
}