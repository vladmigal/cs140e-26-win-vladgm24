# top-level ping demo
PROGS = ping-demo.c

# integration + protocol + driver source
COMMON_SRC := 3-integration/net-irqthread.c \
              2-protocol/net.c \
              1-driver/enc.c

# threading from lab 5
COMMON_SRC += $(CS140E_2026_PATH)/labs/5-threads/code-threads/rpi-thread.c \
              $(CS140E_2026_PATH)/labs/5-threads/code-threads/rpi-thread-asm.S

# interrupt vector table + enable/disable from lab 4
COMMON_SRC += $(CS140E_2026_PATH)/labs/4-interrupts/0-timer-int/interrupts-asm.S

# GPIO interrupt functions from lab 8
COMMON_SRC += $(CS140E_2026_PATH)/labs/8-device-int/2-gpio-int/gpio-int.c

# include paths for enc.h, net.h, and rpi-thread.h
CFLAGS_EXTRA := -I1-driver -I2-protocol \
                -I$(CS140E_2026_PATH)/labs/5-threads/code-threads

BOOTLOADER = my-install

# staff SPI driver, kmalloc
# STAFF_OBJS += $(CS140E_2026_PATH)/libpi/staff-objs/staff-hw-spi.o
STAFF_OBJS += $(CS140E_2026_PATH)/libpi/staff-objs/staff-kmalloc.o

RUN = 1
GREP_STR := 'net:\|enc:\|ping\|ERROR:\|PANIC:\|SUCCESS:'

include $(CS140E_2026_PATH)/libpi/mk/Makefile.robust-v3