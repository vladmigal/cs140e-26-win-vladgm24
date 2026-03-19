// 1. Combined TX/RX test: send a broadcast frame then
//    listen for traffic to exercise both paths end-to-end
#include "rpi.h"
#include "enc.h"

void notmain(void) {
    uart_init();
    printk("test-txrx: starting\n");

    uint8_t mac[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02};
    enc_init(mac);

    // 2. Broadcast frame: all-FF destination means every
    //    device on the network will receive this packet
    uint8_t frame[64];
    memset(frame, 0, sizeof frame);
    memset(&frame[0], 0xFF, 6);
    memcpy(&frame[6], mac, 6);
    frame[12] = 0x08;
    frame[13] = 0x00;

    printk("test-txrx: transmitting broadcast frame\n");
    int sent = enc_send(frame, sizeof frame);
    printk("test-txrx: sent %d bytes\n", sent);

    // 3. Poll for 5 seconds — if the cable is plugged into
    //    a router we should see broadcast traffic (ARP, mDNS)
    printk("test-txrx: listening for packets (5 sec)...\n");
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
    printk("test-txrx: received %d packets total\n", count);
}