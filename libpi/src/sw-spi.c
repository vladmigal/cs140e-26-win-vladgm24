#include "rpi.h"
#include "spi.h"

// SPI0 pinout on the Raspberry Pi.
// pin nums can be found on page 102 of the ARM peripherals doc 
enum {
    SPI0_MISO = 9, 
    SPI0_MOSI = 10,
    SPI0_CLK  = 11,
    SPI0_CE0  = 8,
    SPI0_CE1  = 7,
};

static spi_t spi0_default;
static int spi0_default_init_p;

static inline unsigned spi_half_period_ticks(unsigned div) {
    // Match hardware API shape: bigger divider => slower transfers.
    // We keep this conservative so NRF parts stay reliable.
    if(div < 2)
        div = 2;
    return div / 2;
}

static inline void spi_delay(unsigned ticks) {
    if(ticks)
        delay_cycles(ticks);
    else
        asm volatile("nop");
}

static unsigned spi_select_to_pin(unsigned chip_select) {
    switch(chip_select) {
    case 0:
    case SPI_CE0:
        return SPI0_CE0;
    case 1:
    case SPI_CE1:
        return SPI0_CE1;
    default:
        panic("invalid SPI chip-select=%d\n", chip_select);
    }
}

spi_t spi_n_init(unsigned chip_select, unsigned clk_div) {
    unsigned ce = spi_select_to_pin(chip_select);

    gpio_set_input(SPI0_MISO);
    gpio_set_output(SPI0_MOSI);
    gpio_set_output(SPI0_CLK);
    gpio_set_output(ce);

    // SPI mode 0 idle state.
    gpio_write(SPI0_CLK, 0);
    gpio_write(SPI0_MOSI, 0);
    gpio_write(ce, 1);

    dev_barrier();
    return (spi_t) {
        .chip = (ce == SPI0_CE0) ? 0 : 1,
        .div = clk_div,
        .mosi = SPI0_MOSI,
        .miso = SPI0_MISO,
        .clk = SPI0_CLK,
        .ce = ce,
    };
}

int spi_n_transfer(spi_t s, uint8_t rx[], const uint8_t tx[], unsigned nbytes) {
    assert(nbytes > 0);
    assert(rx);
    assert(tx);

    unsigned d = spi_half_period_ticks(s.div);

    gpio_write(s.clk, 0);
    gpio_write(s.ce, 0);
    spi_delay(d);

    for(unsigned i = 0; i < nbytes; i++) {
        uint8_t out = tx[i];
        uint8_t in = 0;

        for(int bit = 7; bit >= 0; bit--) {
            gpio_write(s.mosi, (out >> bit) & 1);
            spi_delay(d);

            // Mode 0: sample on rising edge.
            gpio_write(s.clk, 1);
            spi_delay(d);
            in |= (gpio_read(s.miso) & 1) << bit;
            gpio_write(s.clk, 0);
        }
        rx[i] = in;
    }

    spi_delay(d);
    gpio_write(s.ce, 1);
    dev_barrier();
    return 0;
}

void spi_init(unsigned chip_select, unsigned clock_divider) {
    spi0_default = spi_n_init(chip_select, clock_divider);
    spi0_default_init_p = 1;
}

int spi_transfer(uint8_t rx[], const uint8_t tx[], unsigned nbytes) {
    if(!spi0_default_init_p)
        panic("spi_transfer: call spi_init first\n");
    return spi_n_transfer(spi0_default, rx, tx, nbytes);
}
