// 1. Test enc_send: build a minimal broadcast Ethernet
//    frame and transmit it — if we don't hang, TX works
#include "rpi.h"
#include "enc.h"

void notmain(void) {
    uart_init();
    printk("test-send: starting\n");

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

    printk("test-send: transmitting broadcast frame\n");
    int sent = enc_send(frame, sizeof frame);
    printk("test-send: sent %d bytes, TX works\n", sent);
}