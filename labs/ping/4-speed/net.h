#ifndef __NET_H__
#define __NET_H__

#include "rpi.h"
#include "enc.h"

// 1. Ethernet header — 14 bytes that prepend every frame
//    on the wire, identifying source, destination, and type
typedef struct __attribute__((packed)) {
    uint8_t  dst[6];
    uint8_t  src[6];
    uint16_t type;
} eth_hdr_t;

#define ETH_TYPE_ARP 0x0806
#define ETH_TYPE_IP  0x0800

// 2. ARP packet — lets devices discover each other's MAC
//    address given an IP, essential before any IP traffic
typedef struct __attribute__((packed)) {
    uint16_t htype;
    uint16_t ptype;
    uint8_t  hlen;
    uint8_t  plen;
    uint16_t oper;
    uint8_t  sha[6];
    uint8_t  spa[4];
    uint8_t  tha[6];
    uint8_t  tpa[4];
} arp_pkt_t;

#define ARP_REQUEST 0x0001
#define ARP_REPLY   0x0002

// 3. IPv4 header — 20 bytes minimum, carries the source
//    and destination IP addresses plus protocol identifier
typedef struct __attribute__((packed)) {
    uint8_t  ver_ihl;
    uint8_t  tos;
    uint16_t len;
    uint16_t id;
    uint16_t frag;
    uint8_t  ttl;
    uint8_t  proto;
    uint16_t checksum;
    uint8_t  src[4];
    uint8_t  dst[4];
} ip_hdr_t;

#define IP_PROTO_ICMP 0x01

// 4. ICMP header — we only handle echo request/reply,
//    which is the protocol behind the ping command
typedef struct __attribute__((packed)) {
    uint8_t  type;
    uint8_t  code;
    uint16_t checksum;
    uint16_t id;
    uint16_t seq;
} icmp_hdr_t;

#define ICMP_ECHO_REQUEST 8
#define ICMP_ECHO_REPLY   0

// 5. Byte order helpers — the wire uses big-endian but
//    the Pi's ARM core is little-endian, so we swap
static inline uint16_t htons(uint16_t x) {
    return (x >> 8) | (x << 8);
}
static inline uint16_t ntohs(uint16_t x) {
    return htons(x);
}

// 6. IP checksum — ones' complement sum required by
//    both IP and ICMP headers (RFC 791, RFC 792)
uint16_t ip_checksum(const void *buf, unsigned len);

// 7. Network stack state — holds our MAC and IP so
//    every handler knows our identity on the network
typedef struct {
    uint8_t mac[6];
    uint8_t ip[4];
    uint8_t leds;
} net_t;

// 8. Driver interface — init brings up the enc and
//    stores our identity, poll processes one frame
void     net_init(net_t *net, const uint8_t mac[6], const uint8_t ip[4], uint8_t leds);
void     net_poll(net_t *net);

// 9. Protocol handlers — each layer parses its header
//    and either responds or dispatches to the next layer
void     net_send_eth(net_t *net, const uint8_t dst[6], uint16_t type,
                      const uint8_t *payload, uint16_t len);
void     net_handle_arp(net_t *net, const uint8_t *frame, uint16_t len);
void     net_handle_ip(net_t *net, const uint8_t *frame, uint16_t len);
void     net_handle_icmp(net_t *net, const ip_hdr_t *ip,
                         const uint8_t *icmp_data, uint16_t icmp_len);

#endif