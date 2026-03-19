// 1. Test ARP only: respond to ARP requests but ignore
//    everything else, ping should resolve MAC but timeout

//    Notes: May need to clear ARP cache in subsequent 
//           ARP only test runs with sudo arp -d [ip]
#include "rpi.h"
#include "net.h"

void notmain(void) {
    uart_init();
    printk("test-arp: starting\n");

    uint8_t mac[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02};
    uint8_t ip[4]  = {192, 168, 86, 200}; // depends on subnet
    uint8_t leds = 0;

    net_t net;
    net_init(&net, mac, ip, leds);

    // 2. Only handle ARP frames — ICMP/IP packets are
    //    silently dropped to isolate the ARP test
    printk("test-arp: listening on %d.%d.%d.%d (10 sec)...\n",
        ip[0], ip[1], ip[2], ip[3]);
    uint8_t buf[1518];
    uint32_t start = timer_get_usec();
    while(timer_get_usec() - start < 10000000) {
        uint16_t len = enc_recv(buf, sizeof buf);
        if(len == 0)
            continue;
        const eth_hdr_t *eth = (const eth_hdr_t *)buf;
        if(ntohs(eth->type) == ETH_TYPE_ARP)
            net_handle_arp(&net, buf, len);
    }
    printk("test-arp: done\n");
}