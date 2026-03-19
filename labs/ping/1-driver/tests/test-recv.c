// 1. Test enc_recv: listen for broadcast traffic from
//    the network to confirm the receive path works
#include "rpi.h"
#include "enc.h"

void notmain(void) {
    uart_init();
    printk("test-recv: starting\n");

    uint8_t mac[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02};
    enc_init(mac);

    // 2. Poll for 5 seconds — any device on the local
    //    network will generate broadcast traffic (ARP, mDNS)
    printk("test-recv: listening for packets (5 sec)...\n");
    uint8_t buf[1518];
    uint32_t start = timer_get_usec();
    unsigned count = 0;
    while(timer_get_usec() - start < 5000000) {
        uint16_t len = enc_recv(buf, sizeof buf);
        if(len > 0) {
            printk("  recv: %d bytes, dst=%x:%x:%x:%x:%x:%x\n",
                len, buf[0], buf[1], buf[2], buf[3], buf[4], buf[5]);
            count++;
        }
    }
    printk("test-recv: received %d packets total\n", count);
    assert(count > 0);
}