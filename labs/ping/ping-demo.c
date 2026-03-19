// 1. Ping demo: interrupt-driven network stack with LED
//    pipeline visualization — RX, PROC, TX light in sequence
#include "rpi.h"
#include "net.h"
#include "rpi-thread.h"

void int_net_init(net_t *net);

#define LED_THREAD 20

// 2. Independent blink thread — accelerates then
//    decelerates in a breathing pattern to show concurrency
void blink_thread(void *arg) {
    gpio_set_output(LED_THREAD);
    int delay = 20;
    int step = 50;

    while(1) {
        gpio_set_on(LED_THREAD);
        uint32_t start = timer_get_usec();
        while(timer_get_usec() - start < (unsigned)delay * 1000)
            rpi_yield();

        gpio_set_off(LED_THREAD);
        start = timer_get_usec();
        while(timer_get_usec() - start < (unsigned)delay * 1000)
            rpi_yield();

        delay += step;
        if(delay >= 700) step = -50;
        if(delay <= 20)  step = 50;
    }
}

void notmain(void) {
    uart_init();

    // 3. Banner — printed once at startup
    printk("========================================\n");
    printk("  bare-metal ping — cs140e final project\n");
    printk("========================================\n");
    printk("  SPI + ENC28J60 driver    (phase 1)\n");
    printk("  ARP / IPv4 / ICMP stack  (phase 2)\n");
    printk("  IRQ + threads            (phase 3)\n");
    printk("  LED pipeline: RX → PROC → TX\n");
    printk("========================================\n");

    uint8_t mac[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02};
    uint8_t ip[4]  = {192, 168, 68, 200};
    uint8_t leds = 1; // LEDS OFF OR ON

    // 4. Init network with LED visualization enabled —
    //    each ping lights RX, PROC, TX in sequence
    net_t net;
    net_init(&net, mac, ip, leds);

    // 5. Fork the blink thread for visual concurrency,
    //    then set up interrupt-driven networking
    rpi_fork(blink_thread, 0);
    int_net_init(&net);

    printk("  listening on %d.%d.%d.%d\n", ip[0], ip[1], ip[2], ip[3]);
    printk("  ping me!\n");
    printk("========================================\n");

    rpi_thread_start();
}