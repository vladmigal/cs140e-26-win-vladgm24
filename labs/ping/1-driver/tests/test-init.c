// 1. Minimal test: init the enc and read its silicon
//    revision to confirm SPI communication works
#include "rpi.h"
#include "enc.h"

void notmain(void) {
    uart_init();

    printk("test-init: starting enc28j60 SPI test\n");

    uint8_t mac[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02};
    enc_init(mac);

    // verify a few critical registers took the values we wrote
    assert(enc_rcr(MACON1) == (MACON1_MARXEN | MACON1_TXPAUS | MACON1_RXPAUS));
    assert(enc_rcr(MAMXFLL) == (1518 & 0xFF));
    assert(enc_rcr(MAMXFLH) == (1518 >> 8));
    assert(enc_rcr(MAADR1) == 0xDE);
    assert(enc_rcr(MAADR2) == 0xAD);
    assert(enc_rcr(ECON1) & ECON1_RXEN);

    printk("test-init: success! enc is alive over SPI\n");
}