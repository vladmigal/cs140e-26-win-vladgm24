// spi implementation using serial peripheral hardware 
// all page numbers refer to the peripheral manual  

#include "rpi.h"
#include "spi.h"

// SP registers (Page 152)
// Use volatile for all members to ensure hardware reads/writes aren't cached
typedef struct {
    volatile uint32_t cs;   // Control and Status
    volatile uint32_t fifo; // TX and RX Data FIFO
    volatile uint32_t clk;  // Clock Divider
    volatile uint32_t dlen; // Data Length
    volatile uint32_t ltoh; // Output Hold Delay
    volatile uint32_t dc;   // DMA Configuration
} bcm2835_spi_t;

//  The base address of this SPI0 interface is 0x7E204000 (page 152)
#define SPI0_BASE_ADDR 0x20204000
static bcm2835_spi_t * const spi = (bcm2835_spi_t *)SPI0_BASE_ADDR;

// CS Register Bits (page 153 of arm peripherals)
// note CS offset is at 0x0 from base
#define SPI_CS_LEN_LONG  (1 << 25)
#define SPI_CS_DMA_LEN   (1 << 24)
#define SPI_CS_RXF       (1 << 20) // RX FIFO full
#define SPI_CS_RXR       (1 << 19) // RX FIFO needs reading (>= 3/4 full)
#define SPI_CS_TXD       (1 << 18) // TX FIFO can accept data
#define SPI_CS_RXD       (1 << 17) // RX FIFO contains data
#define SPI_CS_DONE      (1 << 16) // Transfer done
#define SPI_CS_CLEAR_RX  (1 << 5)
#define SPI_CS_CLEAR_TX  (1 << 4)
#define SPI_CS_CPOL      (1 << 3)
#define SPI_CS_CPHA      (1 << 2)
#define SPI_CS_TA        (1 << 7)  // Transfer Active

enum {
    SPI0_MISO = 9, 
    SPI0_MOSI = 10,
    SPI0_CLK  = 11,
    SPI0_CE0  = 8,
    SPI0_CE1  = 7,
};

// Translate libpi/include/spi.h chip-select encoding into the value we
// place into the SPI0 CS bits.
static unsigned spi_chip_select_to_cs(unsigned chip_select) {
    if(chip_select == 0 || chip_select == SPI_CE0)
        return 0;
    if(chip_select == 1 || chip_select == SPI_CE1)
        return 1;
    panic("invalid SPI chip-select=%d\n", chip_select);
}

// Ensure divider is at least 12 and even for reliability
// My NRF test fails without this normalization 
// page 1 of ENC28J60 says SPI Interface with Clock Speeds Up to 20 MHz
// SCK pin toggles at core clock / divider 
// pi core clock runs at 250 MH from maibox (250/12 = 20/8 MHz) 
static unsigned spi_normalize_clock_div(unsigned div) {
    if(div < 12)
        div = 12;
    if(div & 1)
        div++;
    return div;
}

static int spi0_initialized = 0;

void spi_init(unsigned chip_select, unsigned clock_divider) {
    // 1. Set GPIO pins 7-11 to ALT0 (Hardware SPI0) page 102 
    gpio_set_function(SPI0_CE1, GPIO_FUNC_ALT0); 
    gpio_set_function(SPI0_CE0, GPIO_FUNC_ALT0); 
    gpio_set_function(SPI0_MISO, GPIO_FUNC_ALT0);
    gpio_set_function(SPI0_MOSI, GPIO_FUNC_ALT0); 
    gpio_set_function(SPI0_CLK, GPIO_FUNC_ALT0); 
    dev_barrier();
    
    // 2. Initialize the peripheral
    spi->cs = SPI_CS_CLEAR_RX | SPI_CS_CLEAR_TX; // Clear FIFOs
    spi->clk = spi_normalize_clock_div(clock_divider);
    
    // Set Mode 0 and select the chip
    uint32_t cs = spi_chip_select_to_cs(chip_select);
    spi->cs = cs;
    
    // Track on for spi transfer
    spi0_initialized = 1;
    
    dev_barrier();
}

// Simple Transfer: Optimized for the default initialized device
int spi_transfer(uint8_t rx[], const uint8_t tx[], unsigned nbytes) {
    if(!spi0_initialized) panic("spi_transfer: call spi_init first\n");

    // Clear FIFOs and Set Transfer Active (TA)
    spi->cs |= SPI_CS_CLEAR_RX | SPI_CS_CLEAR_TX | SPI_CS_TA;

    unsigned tx_count = 0;
    unsigned rx_count = 0;

    while (rx_count < nbytes) {
        while (tx_count < nbytes && (spi->cs & SPI_CS_TXD)) {
            spi->fifo = tx[tx_count++];
        }
        while (rx_count < nbytes && (spi->cs & SPI_CS_RXD)) {
            rx[rx_count++] = spi->fifo;
        }
    }

    while (!(spi->cs & SPI_CS_DONE));
    spi->cs &= ~SPI_CS_TA;
    dev_barrier();

    return 0;
}

// Explicit Init: Returns a configuration struct
spi_t spi_n_init(unsigned chip_select, unsigned clk_div) {
    for(int i = 7; i <= 11; i++) 
        gpio_set_function(i, GPIO_FUNC_ALT0);

    dev_barrier();
    spi->cs = SPI_CS_CLEAR_RX | SPI_CS_CLEAR_TX; 
    clk_div = spi_normalize_clock_div(clk_div);
    spi->clk = clk_div;
    dev_barrier();

    return (spi_t) {
        .chip = spi_chip_select_to_cs(chip_select),
        .div = clk_div,
    };
}

// Explicit Transfer: Reconfigures hardware based on s
int spi_n_transfer(spi_t s, uint8_t rx[], const uint8_t tx[], unsigned nbytes) {
    assert(nbytes > 0 && rx && tx);

    // Re-configure hardware for this specific transfer
    spi->clk = spi_normalize_clock_div(s.div);
    uint32_t cs = (s.chip & 0x3) | SPI_CS_CLEAR_RX | SPI_CS_CLEAR_TX;
    spi->cs = cs;

    dev_barrier();
    spi->cs = cs | SPI_CS_TA;

    unsigned tx_p = 0, rx_p = 0;
    while (rx_p < nbytes) {
        while (tx_p < nbytes && (spi->cs & SPI_CS_TXD))
            spi->fifo = tx[tx_p++];
        while (rx_p < nbytes && (spi->cs & SPI_CS_RXD))
            rx[rx_p++] = spi->fifo;
    }

    while (!(spi->cs & SPI_CS_DONE));
    spi->cs &= ~SPI_CS_TA;
    dev_barrier();
    return 0;
}

// test for speed 
// Starts the transfer but DOES NOT turn off TA
void spi_start_transfer(void) {
    spi->cs |= SPI_CS_CLEAR_RX | SPI_CS_CLEAR_TX | SPI_CS_TA;
}

// Ends the transfer by turning off TA
void spi_end_transfer(void) {
    while (!(spi->cs & SPI_CS_DONE));
    spi->cs &= ~SPI_CS_TA;
}

// Sends/Receives bytes without touching the CS (TA) bit
void spi_transfer_bytes(uint8_t rx[], const uint8_t tx[], unsigned nbytes) {
    unsigned tx_count = 0, rx_count = 0;
    while (rx_count < nbytes) {
        while (tx_count < nbytes && (spi->cs & SPI_CS_TXD)) {
            uint8_t out = tx ? tx[tx_count] : 0;
            spi->fifo = out; // Send 0 if tx is null
            tx_count++;
        }
        while (rx_count < nbytes && (spi->cs & SPI_CS_RXD)) {
            uint8_t b = spi->fifo;
            if (rx) rx[rx_count++] = b; // Store only if rx is not null
            else rx_count++;
        }
    }
}
