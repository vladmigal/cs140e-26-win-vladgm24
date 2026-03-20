# build test-init.bin to verify SPI communication with the enc
PROGS = tests/test-init.c tests/test-send.c tests/test-recv.c tests/test-txrx.c

# our enc driver gets linked with every test program
COMMON_SRC += enc.c
COMMON_SRC += spi.c 

BOOTLOADER = my-install

# old version of staff SPI driver (we use SPI0 to talk to the enc)
# libpi includes spi.c so we don't need to use this
# STAFF_OBJS += $(CS140E_2026_PATH)/libpi/staff-objs/staff-hw-spi.o

RUN = 1
GREP_STR := 'enc:\|ERROR:\|PANIC:\|SUCCESS:'

include $(CS140E_2026_PATH)/libpi/mk/Makefile.robust-v3