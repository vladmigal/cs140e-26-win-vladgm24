#include "net.h"
#include <string.h>

#define LED_RX   12
#define LED_TX   13

// 1. Ones complement checksum required by both IP and
//    ICMP — sum 16-bit words, fold carries, invert (RFC 791)
uint16_t ip_checksum(const void *buf, unsigned len) {
    const uint8_t *p = buf;
    uint32_t sum = 0;

    for(unsigned i = 0; i < len - 1; i += 2)
        sum += (p[i] << 8) | p[i + 1];
    if(len & 1)
        sum += p[len - 1] << 8;

    while(sum >> 16)
        sum = (sum & 0xFFFF) + (sum >> 16);

    return ~sum & 0xFFFF;
}

// 2. Store our MAC and IP identity, then bring up the
//    enc driver so we're ready to send and receive
void net_init(net_t *net, const uint8_t mac[6], const uint8_t ip[4], uint8_t leds) {
    memcpy(net->mac, mac, 6);
    memcpy(net->ip, ip, 4);
    net->leds = leds;
    if(leds) {
        gpio_set_output(LED_RX);
        gpio_set_output(LED_TX);
    }
    enc_init(mac);
}

// 3. Wrap a payload in an Ethernet header and hand it
//    to the enc driver for transmission on the wire
void net_send_eth(net_t *net, const uint8_t dst[6], uint16_t type,
                  const uint8_t *payload, uint16_t len) {
    uint8_t frame[14 + len];
    eth_hdr_t *eth = (eth_hdr_t *)frame;

    memcpy(eth->dst, dst, 6);
    memcpy(eth->src, net->mac, 6);
    eth->type = htons(type);
    memcpy(frame + 14, payload, len);

    enc_send(frame, 14 + len);
    // if(net->leds) {
    //     gpio_set_on(LED_TX);
    //     delay_ms(50);
    // }
}

// 4. Handle an incoming ARP request — if someone asks
//    for our IP, reply with our MAC so they can reach us
void net_handle_arp(net_t *net, const uint8_t *frame, uint16_t len) {
    const eth_hdr_t *eth = (const eth_hdr_t *)frame;
    const arp_pkt_t *arp = (const arp_pkt_t *)(frame + 14);

    if(len < 14 + sizeof(arp_pkt_t))
        return;
    if(ntohs(arp->oper) != ARP_REQUEST)
        return;
    if(memcmp(arp->tpa, net->ip, 4) != 0)
        return;

    // printk("net: arp request for our IP from %d.%d.%d.%d\n",
    //     arp->spa[0], arp->spa[1], arp->spa[2], arp->spa[3]);

    arp_pkt_t reply;
    reply.htype = htons(1);
    reply.ptype = htons(0x0800);
    reply.hlen  = 6;
    reply.plen  = 4;
    reply.oper  = htons(ARP_REPLY);
    memcpy(reply.sha, net->mac, 6);
    memcpy(reply.spa, net->ip, 4);
    memcpy(reply.tha, arp->sha, 6);
    memcpy(reply.tpa, arp->spa, 4);

    net_send_eth(net, eth->src, ETH_TYPE_ARP,
                 (const uint8_t *)&reply, sizeof(reply));
}

// 5. Handle an ICMP echo request — build a reply with
//    swapped addresses, recomputed checksums, same payload
void net_handle_icmp(net_t *net, const ip_hdr_t *req_ip,
                     const uint8_t *icmp_data, uint16_t icmp_len) {
    const icmp_hdr_t *req_icmp = (const icmp_hdr_t *)icmp_data;
    
    if(icmp_len < sizeof(icmp_hdr_t))
        return;
    if(req_icmp->type != ICMP_ECHO_REQUEST)
        return;

    // printk("net: icmp echo request from %d.%d.%d.%d\n",
    //     req_ip->src[0], req_ip->src[1], req_ip->src[2], req_ip->src[3]);

    // 6. Build the IP + ICMP reply as one contiguous
    //    buffer, then send it wrapped in an Ethernet frame
    uint16_t total = 20 + icmp_len;
    uint8_t buf[total];
    memset(buf, 0, total);

    ip_hdr_t *ip = (ip_hdr_t *)buf;
    ip->ver_ihl  = 0x45;
    ip->ttl      = 64;
    ip->proto    = IP_PROTO_ICMP;
    ip->len      = htons(total);
    memcpy(ip->src, net->ip, 4);
    memcpy(ip->dst, req_ip->src, 4);
    ip->checksum = htons(ip_checksum(ip, 20));

    icmp_hdr_t *icmp = (icmp_hdr_t *)(buf + 20);
    memcpy(buf + 20, icmp_data, icmp_len);
    icmp->type     = ICMP_ECHO_REPLY;
    icmp->checksum = 0;
    icmp->checksum = htons(ip_checksum(icmp, icmp_len));

    const eth_hdr_t *req_eth = (const eth_hdr_t *)((const uint8_t *)req_ip - 14);
    uint8_t dst_mac[6];
    memcpy(dst_mac, req_eth->src, 6);

    net_send_eth(net, dst_mac, ETH_TYPE_IP, buf, total);

}

// 7. Handle an incoming IP packet — check it's addressed
//    to us and carries ICMP, then dispatch to the handler
void net_handle_ip(net_t *net, const uint8_t *frame, uint16_t len) {
    const ip_hdr_t *ip = (const ip_hdr_t *)(frame + 14);

    if(len < 14 + 20)
        return;
    if(memcmp(ip->dst, net->ip, 4) != 0)
        return;
    if(ip->proto != IP_PROTO_ICMP)
        return;

    uint16_t ip_hdr_len = (ip->ver_ihl & 0x0F) * 4;
    const uint8_t *icmp_data = frame + 14 + ip_hdr_len;
    uint16_t icmp_len = ntohs(ip->len) - ip_hdr_len;

    net_handle_icmp(net, ip, icmp_data, icmp_len);
}

// 8. Main poll loop — receive one frame from the enc
//    and dispatch it based on Ethertype (ARP or IP)
void net_poll(net_t *net) {
    uint8_t frame[1518];
    uint16_t len = enc_recv(frame, sizeof frame);
    if(len == 0)
        return;
    // if(net->leds) {
    //     gpio_set_on(LED_RX);
    //     delay_ms(50);
    // }

    const eth_hdr_t *eth = (const eth_hdr_t *)frame;
    uint16_t type = ntohs(eth->type);
    

    if(type == ETH_TYPE_ARP)
        net_handle_arp(net, frame, len);
    else if(type == ETH_TYPE_IP)
        net_handle_ip(net, frame, len);

    if(net->leds) {
        gpio_set_off(LED_RX);
        gpio_set_off(LED_TX);
    }
}