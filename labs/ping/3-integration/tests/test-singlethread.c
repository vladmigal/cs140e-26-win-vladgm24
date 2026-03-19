// 1. Integration test: interrupt-driven ping using a
//    separate network thread instead of a polling loop
#include "rpi.h"
#include "net.h"
#include "rpi-thread.h"

void int_net_init(net_t *net);

void notmain(void) {
    uart_init();
    printk("test-singlethread: starting\n");

    uint8_t mac[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02};
    uint8_t ip[4]  = {192, 168, 68, 200};
    uint8_t leds = 0;

    net_t net;
    net_init(&net, mac, ip, leds);

    // 2. Set up interrupt-driven networking and fork
    //    the network thread, then run the scheduler
    int_net_init(&net);

    printk("test-singlethread: listening on %d.%d.%d.%d\n",
        ip[0], ip[1], ip[2], ip[3]);
    rpi_thread_start();

    printk("test-singlethread: done\n");
}