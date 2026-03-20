# build test programs for the protocol layer
# PROGS += tests/test-parse.c
# PROGS += tests/test-arp.c
PROGS += tests/test-ping.c

# protocol + driver code linked with every test
COMMON_SRC += net.c ../1-driver/enc.c
COMMON_SRC += ../1-driver/spi.c

CFLAGS_EXTRA := -I../1-driver

BOOTLOADER = my-install

# staff SPI driver (we use SPI0 to talk to the enc)
# STAFF_OBJS += $(CS140E_2026_PATH)/libpi/staff-objs/staff-hw-spi.o

RUN = 1
GREP_STR := 'net:\|enc:\|ERROR:\|PANIC:\|SUCCESS:'

include $(CS140E_2026_PATH)/libpi/mk/Makefile.robust-v3