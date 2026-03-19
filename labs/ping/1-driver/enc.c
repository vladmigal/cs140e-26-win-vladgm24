#include "enc.h"

// 1. Track which bank is currently selected so we only
//    switch when we actually need a different one
static uint8_t cur_bank = 0;
static uint16_t next_pkt = ENC_RXST;

// 2. Switch the active register bank by writing ECON1's
//    BSEL bits — shared registers never need bank switching
void enc_bank_sel(uint8_t reg) {
    if(ENC_ADDR(reg) >= 0x1B)
        return;

    uint8_t bank = ENC_BANK_NUM(reg);
    if(bank == cur_bank)
        return;
    enc_bfc(ECON1, 0x03);
    enc_bfs(ECON1, bank & 0x03);
    cur_bank = bank;
}

// 3. Read one control register — MAC/MII registers insert
//    a dummy byte before the real data (datasheet p27)
uint8_t enc_rcr(uint8_t reg) {
    enc_bank_sel(reg);
    uint8_t addr = ENC_ADDR(reg);

    if(ENC_IS_MAC_MII(reg)) {
        uint8_t tx[3] = { ENC_RCR | addr, 0, 0 };
        uint8_t rx[3] = {0};
        spi_transfer(rx, tx, 3);
        return rx[2];
    } else {
        uint8_t tx[2] = { ENC_RCR | addr, 0 };
        uint8_t rx[2] = {0};
        spi_transfer(rx, tx, 2);
        return rx[1];
    }
}

// 4. Write one control register — same two-byte format
//    for all register types, no dummy byte distinction
void enc_wcr(uint8_t reg, uint8_t val) {
    enc_bank_sel(reg);
    uint8_t tx[2] = { ENC_WCR | ENC_ADDR(reg), val };
    uint8_t rx[2];
    spi_transfer(rx, tx, 2);
}

// 5. Bit field set/clear — atomically sets or clears
//    individual bits without a read-modify-write cycle
void enc_bfs(uint8_t reg, uint8_t mask) {
    enc_bank_sel(reg);
    uint8_t tx[2] = { ENC_BFS | ENC_ADDR(reg), mask };
    uint8_t rx[2];
    spi_transfer(rx, tx, 2);
}

void enc_bfc(uint8_t reg, uint8_t mask) {
    enc_bank_sel(reg);
    uint8_t tx[2] = { ENC_BFC | ENC_ADDR(reg), mask };
    uint8_t rx[2];
    spi_transfer(rx, tx, 2);
}

// 6. Write raw bytes into the enc's buffer memory using
//    the WBM command — auto-increments the write pointer
void enc_write_buf(const uint8_t *buf, uint16_t len) {
    // uint8_t tx[len + 1];
    // uint8_t rx[len + 1];
    // tx[0] = ENC_WBM;
    // memcpy(&tx[1], buf, len);
    // spi_transfer(rx, tx, len + 1);
    uint8_t cmd = ENC_WBM;
    spi_start_transfer();
    spi_transfer_bytes(0, &cmd, 1);   // Send command
    spi_transfer_bytes(0, buf, len);  // Send data directly from 'buf'
    spi_end_transfer();
}

// 7. Read raw bytes from the enc's buffer memory using
//    the RBM command — auto-increments the read pointer
void enc_read_buf(uint8_t *buf, uint16_t len) {
    // uint8_t tx[len + 1];
    // uint8_t rx[len + 1];
    // memset(tx, 0, len + 1);
    // tx[0] = ENC_RBM;
    // spi_transfer(rx, tx, len + 1);
    // memcpy(buf, &rx[1], len);
    uint8_t cmd = ENC_RBM;
    spi_start_transfer();
    spi_transfer_bytes(0, &cmd, 1);   // Send command
    spi_transfer_bytes(buf, 0, len);  // Read data directly into 'buf'
    spi_end_transfer();
}

// 8. Full chip init: SPI setup, soft reset, buffer config,
//    MAC settings, and enable receive (datasheet Section 6)
void enc_init(const uint8_t mac[6]) {
    unsigned clock_div = 12; 
    spi_init(0, clock_div);
    delay_ms(200);

    uint8_t tx[1] = { ENC_SRC };
    uint8_t rx[1];
    spi_transfer(rx, tx, 1);
    delay_ms(2);

    while(!(enc_rcr(ESTAT) & ESTAT_CLKRDY))
        ;

    uint8_t rev = enc_rcr(EREVID);
    printk("enc: silicon revision = %x\n", rev);
    assert(rev > 0);

    next_pkt = ENC_RXST;

    // 9. Carve the 8KB SRAM into RX and TX regions and
    //    set the hardware read pointer to the RX start
    enc_wcr(ERXSTL, ENC_RXST & 0xFF);
    enc_wcr(ERXSTH, ENC_RXST >> 8);
    enc_wcr(ERXNDL, ENC_RXND & 0xFF);
    enc_wcr(ERXNDH, ENC_RXND >> 8);
    enc_wcr(ERXRDPTL, ENC_RXST & 0xFF);
    enc_wcr(ERXRDPTH, ENC_RXST >> 8);

    // 10. Accept unicast + broadcast frames and verify
    //     CRC on all incoming packets (Section 8.0, Table 8-1)
    enc_wcr(ERXFCON, 0xA1);

    // 11. Configure the MAC layer: enable RX, auto-pad to
    //     60 bytes, append CRC, and set inter-packet gaps
    enc_wcr(MACON1, MACON1_MARXEN | MACON1_TXPAUS | MACON1_RXPAUS);
    enc_wcr(MACON3, MACON3_PADCFG0 | MACON3_TXCRCEN | MACON3_FRMLNEN);
    enc_wcr(MACON4, MACON4_DEFER);
    enc_wcr(MAMXFLL, 1518 & 0xFF);
    enc_wcr(MAMXFLH, 1518 >> 8);
    enc_wcr(MABBIPG, 0x12);
    enc_wcr(MAIPGL, 0x12);
    enc_wcr(MAIPGH, 0x0C);

    // 12. Program our MAC address so the enc knows which
    //     unicast packets on the wire belong to us
    enc_wcr(MAADR1, mac[0]);
    enc_wcr(MAADR2, mac[1]);
    enc_wcr(MAADR3, mac[2]);
    enc_wcr(MAADR4, mac[3]);
    enc_wcr(MAADR5, mac[4]);
    enc_wcr(MAADR6, mac[5]);

    // 13. Start listening — the enc will now capture
    //     matching frames into the RX buffer for us
    enc_bfs(ECON1, ECON1_RXEN);

    printk("enc: init complete, rx enabled\n");
}

// 14. Transmit one Ethernet frame: write a control byte +
//     frame data into the TX buffer, then trigger send
int enc_send(const uint8_t *frame, uint16_t len) {
    enc_wcr(ETXSTL, ENC_TXST & 0xFF);
    enc_wcr(ETXSTH, ENC_TXST >> 8);
    enc_wcr(EWRPTL, ENC_TXST & 0xFF);
    enc_wcr(EWRPTH, ENC_TXST >> 8);
    enc_wcr(ETXNDL, (ENC_TXST + len) & 0xFF);
    enc_wcr(ETXNDH, (ENC_TXST + len) >> 8);

    uint8_t control = 0x00;
    enc_write_buf(&control, 1);
    enc_write_buf(frame, len);

    enc_bfc(EIR, EIR_TXIF);
    enc_bfs(ECON1, ECON1_TXRTS);

    while(!(enc_rcr(EIR) & EIR_TXIF))
        ;
    enc_bfc(ECON1, ECON1_TXRTS);

    return len;
}

// 15. Receive one Ethernet frame: read the enc's internal
//     header for length/status, copy frame, free buffer space
uint16_t enc_recv(uint8_t *frame, uint16_t max_len) {
    if(enc_rcr(EPKTCNT) == 0)
        return 0;

    enc_wcr(ERDPTL, next_pkt & 0xFF);
    enc_wcr(ERDPTH, next_pkt >> 8);

    uint8_t hdr[6];
    enc_read_buf(hdr, 6);

    uint16_t next = hdr[0] | (hdr[1] << 8);
    uint16_t pkt_len = (hdr[2] | (hdr[3] << 8)) - 4;

    if(pkt_len > max_len) pkt_len = max_len;
    enc_read_buf(frame, pkt_len);

    next_pkt = next;
    enc_wcr(ERXRDPTL, next_pkt & 0xFF);
    enc_wcr(ERXRDPTH, next_pkt >> 8);
    enc_bfs(ECON2, ECON2_PKTDEC);

    return pkt_len;
}