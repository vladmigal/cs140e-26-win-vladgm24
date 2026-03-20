// 1. End-to-end ping test: init the full network stack
//    and handle all traffic — ARP, IP, and ICMP replies.
#include "rpi.h"
#include "net.h"

void notmain(void) {
    uart_init();
    printk("test-ping: starting\n");

    uint8_t mac[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02};
    uint8_t ip[4]  = {192, 168, 1, 200}; // Depends on subnet
    uint8_t leds = 0;

    net_t net;
    net_init(&net, mac, ip, leds);

    // 2. Poll forever — responds to ARP requests and
    //    ICMP echo requests until the Pi is power-cycled
    printk("test-ping: listening on %d.%d.%d.%d\n",
        ip[0], ip[1], ip[2], ip[3]);
    while(1)
        net_poll(&net);
}