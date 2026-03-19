#ifndef __ENC_H__
#define __ENC_H__

#include "rpi.h"
#include "spi.h"

// 1. SPI opcodes — first byte of every SPI transaction
//    tells the enc what operation we want (Table 4-1, p26)
enum {
    ENC_RCR = 0x00,
    ENC_RBM = 0x3A,
    ENC_WCR = 0x40,
    ENC_WBM = 0x7A,
    ENC_BFS = 0x80,
    ENC_BFC = 0xA0,
    ENC_SRC = 0xFF,
};

// 2. We pack each register's bank (0-3) and address into
//    one byte so our helpers can auto-switch banks as needed
#define ENC_BANK(b, addr) ((b) << 5 | (addr))
#define ENC_ADDR(r)       ((r) & 0x1F)
#define ENC_BANK_NUM(r)   (((r) & 0x7F) >> 5)
#define ENC_MAC_MII       0x80
#define ENC_IS_MAC_MII(r) ((r) & ENC_MAC_MII)

// 3. These control/status registers live at the same address
//    regardless of which bank is selected — always accessible
enum {
    EIE   = 0x1B,
    EIR   = 0x1C,
    ESTAT = 0x1D,
    ECON2 = 0x1E,
    ECON1 = 0x1F,
};

#define ESTAT_CLKRDY (1 << 0)
#define ECON1_TXRTS  (1 << 3)
#define ECON1_RXEN   (1 << 2)
#define ECON2_PKTDEC (1 << 6)
#define EIR_TXIF     (1 << 3)
#define EIE_INTIE   (1 << 7)  // added during phase 3
#define EIE_PKTIE   (1 << 6)  // added during phase 3

// 4. Bank 0 — pointers that define where the RX/TX buffers
//    live in the enc's 8KB SRAM and where we read/write next
enum {
    ERDPTL   = ENC_BANK(0, 0x00),
    ERDPTH   = ENC_BANK(0, 0x01),
    EWRPTL   = ENC_BANK(0, 0x02),
    EWRPTH   = ENC_BANK(0, 0x03),
    ETXSTL   = ENC_BANK(0, 0x04),
    ETXSTH   = ENC_BANK(0, 0x05),
    ETXNDL   = ENC_BANK(0, 0x06),
    ETXNDH   = ENC_BANK(0, 0x07),
    ERXSTL   = ENC_BANK(0, 0x08),
    ERXSTH   = ENC_BANK(0, 0x09),
    ERXNDL   = ENC_BANK(0, 0x0A),
    ERXNDH   = ENC_BANK(0, 0x0B),
    ERXRDPTL = ENC_BANK(0, 0x0C),
    ERXRDPTH = ENC_BANK(0, 0x0D),
};

// 5. Bank 1 — filter controls which incoming frames the enc
//    accepts, packet count tracks how many are queued for us
enum {
    ERXFCON = ENC_BANK(1, 0x18),
    EPKTCNT = ENC_BANK(1, 0x19),
};

// 6. Bank 2 — MAC configuration registers that control how
//    the enc frames, pads, and CRCs outgoing Ethernet packets
enum {
    MACON1  = ENC_BANK(2, 0x00) | ENC_MAC_MII,
    MACON3  = ENC_BANK(2, 0x02) | ENC_MAC_MII,
    MACON4  = ENC_BANK(2, 0x03) | ENC_MAC_MII,
    MABBIPG = ENC_BANK(2, 0x04) | ENC_MAC_MII,
    MAIPGL  = ENC_BANK(2, 0x06) | ENC_MAC_MII,
    MAIPGH  = ENC_BANK(2, 0x07) | ENC_MAC_MII,
    MAMXFLL = ENC_BANK(2, 0x0A) | ENC_MAC_MII,
    MAMXFLH = ENC_BANK(2, 0x0B) | ENC_MAC_MII,
};

#define MACON1_MARXEN  (1 << 0)
#define MACON1_RXPAUS  (1 << 2)
#define MACON1_TXPAUS  (1 << 3)
#define MACON3_FULDPX  (1 << 0)
#define MACON3_FRMLNEN (1 << 1)
#define MACON3_TXCRCEN (1 << 4)
#define MACON3_PADCFG0 (1 << 5)
#define MACON4_DEFER   (1 << 6)

// 7. Bank 3 — MAC address registers that tell the enc which
//    unicast packets belong to us, plus the silicon revision
enum {
    MAADR5 = ENC_BANK(3, 0x00) | ENC_MAC_MII,
    MAADR6 = ENC_BANK(3, 0x01) | ENC_MAC_MII,
    MAADR3 = ENC_BANK(3, 0x02) | ENC_MAC_MII,
    MAADR4 = ENC_BANK(3, 0x03) | ENC_MAC_MII,
    MAADR1 = ENC_BANK(3, 0x04) | ENC_MAC_MII,
    MAADR2 = ENC_BANK(3, 0x05) | ENC_MAC_MII,
    EREVID = ENC_BANK(3, 0x12),
};

// 8. Buffer layout — we give most of the enc's 8KB SRAM to
//    the receive buffer since we process one TX at a time
#define ENC_RXST 0x0000
#define ENC_RXND 0x19FF
#define ENC_TXST 0x1A00
#define ENC_TXND 0x1FFF

// 9. Driver interface — thin wrappers around SPI that encode
//    the enc's command format, plus init, send, and receive
uint8_t  enc_rcr(uint8_t reg);
void     enc_wcr(uint8_t reg, uint8_t val);
void     enc_bfs(uint8_t reg, uint8_t mask);
void     enc_bfc(uint8_t reg, uint8_t mask);
void     enc_bank_sel(uint8_t reg);
void     enc_init(const uint8_t mac[6]);
void     enc_write_buf(const uint8_t *buf, uint16_t len);
void     enc_read_buf(uint8_t *buf, uint16_t len);
int      enc_send(const uint8_t *frame, uint16_t len);
uint16_t enc_recv(uint8_t *frame, uint16_t max_len);

#endif