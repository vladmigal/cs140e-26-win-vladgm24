// 1. Test Ethernet parsing: receive frames, print 
//    Ethertype to confirm the protocol layer can
//    identify ARP vs IP vs other traffic
#include "rpi.h"
#include "net.h"

void notmain(void) {
    uart_init();
    printk("test-parse: starting\n");

    uint8_t mac[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02};
    enc_init(mac);

    // 2. Listen for 5 seconds and classify each frame
    //    by its Ethertype field
    printk("test-parse: listening for packets (5 sec)...\n");
    uint8_t buf[1518];
    uint32_t start = timer_get_usec();
    unsigned count = 0;
    while(timer_get_usec() - start < 5000000) {
        uint16_t len = enc_recv(buf, sizeof buf);
        if(len == 0)
            continue;

        const eth_hdr_t *eth = (const eth_hdr_t *)buf;
        uint16_t type = ntohs(eth->type);

        printk("  frame: %d bytes, type=%x", len, type);
        if(type == ETH_TYPE_ARP)
            printk(" (ARP)");
        else if(type == ETH_TYPE_IP)
            printk(" (IPv4)");
        printk(", src=%x:%x:%x:%x:%x:%x\n",
            eth->src[0], eth->src[1], eth->src[2],
            eth->src[3], eth->src[4], eth->src[5]);
        count++;
    }
    printk("test-parse: parsed %d frames\n", count);
    assert(count > 0);
}