#include "rpi.h"
#include "mbox.h"

// dump out the entire messaage.  useful for debug.
void msg_dump(const char *msg, volatile uint32_t *u, unsigned nwords) {
    printk("%s\n", msg);
    for(int i = 0; i < nwords; i++)
        output("u[%d]=%x\n", i,u[i]);
}

/*
  This is given.

  Get board serial
    Tag: 0x00010004
    Request: Length: 0
    Response: Length: 8
    Value: u64: board serial
*/
uint64_t rpi_get_serialnum(void) {
    // 16-byte aligned 32-bit array
    volatile uint32_t msg[8] __attribute__((aligned(16)));

    // make sure aligned
    assert((unsigned)msg%16 == 0);

    msg[0] = 8*4;         // total size in bytes.
    msg[1] = 0;           // sender: always 0.
    msg[2] = 0x00010004;  // serial tag
    msg[3] = 8;           // total bytes avail for reply
    msg[4] = 0;           // request code [0].
    msg[5] = 0;           // space for 1st word of reply 
    msg[6] = 0;           // space for 2nd word of reply 
    msg[7] = 0;   // end tag

    // send and receive message
    mbox_send(MBOX_CH, msg);

#if 0
    // if you want to debug.
    output("got:\n");
    for(int i = 0; i < 8; i++)
        output("msg[%d]=%x\n", i, msg[i]);
#endif

    // should have value for success: 1<<31
    if(msg[1] != 0x80000000)
		panic("invalid response: got %x\n", msg[1]);

    // high bit should be set and reply size
    assert(msg[4] == ((1<<31) | 8));

    // for me the upper 32 bits were never non-zero.  
    // not sure if always true?
    assert(msg[6] == 0);
    return msg[5];
}
// from https://github.com/raspberrypi/firmware/wiki/Mailbox-property-interface
// ag: 0x00010005
// Request:

//     Length: 0

// Response:

//     Length: 8
//     Value:
//         u32: base address in bytes
//         u32: size in bytes


uint32_t rpi_get_memsize(void) {
    // get pi's physical memory size 
    volatile uint32_t msg[8] __attribute__((aligned(16)));
    // make sure aligned
    assert((unsigned)msg%16 == 0);

    msg[0] = 8*4;         // total size in bytes.
    msg[1] = 0;           // sender: always 0.
    msg[2] = 0x00010005;  // memsize tag
    msg[3] = 8;           // total bytes avail for reply
    msg[4] = 0;           // request code [0].
    msg[5] = 0;           // space for 1st word of reply 
    msg[6] = 0;           // space for 2nd word of reply
    msg[7] = 0;   // end tag

    // send and receive message
    mbox_send(MBOX_CH, msg);

     // should have value for success: 1<<31
    if(msg[1] != 0x80000000)
		panic("invalid response: got %x\n", msg[1]);

    // high bit should be set and reply size
    assert(msg[4] == ((1<<31) | 8));

    return msg[6];
}

// Get board model

//     Tag: 0x00010001
//     Request:
//         Length: 0
//     Response:
//         Length: 4
//         Value:
//             u32: board model


uint32_t rpi_get_model(void) {
    // get pi's model number 
    volatile uint32_t msg[8] __attribute__((aligned(16)));
    // make sure aligned
    assert((unsigned)msg%16 == 0);

    msg[0] = 7*4;         // total size in bytes.
    msg[1] = 0;           // sender: always 0.
    msg[2] = 0x00010001;  // model tag
    msg[3] = 4;           // total bytes avail for reply
    msg[4] = 0;           // request code [0].
    msg[5] = 0;           // space for 1st word of reply 
    msg[6] = 0;   // end tag

    // send and receive message
    mbox_send(MBOX_CH, msg);

     // should have value for success: 1<<31
    if(msg[1] != 0x80000000)
		panic("invalid response: got %x\n", msg[1]);

    // high bit should be set and reply size
    assert(msg[4] == ((1<<31) | 4));

    
    return msg[5];
}

// https://www.raspberrypi-spy.co.uk/2012/09/checking-your-raspberry-pi-board-version/
// Get firmware revision

//     Tag: 0x00000001
//     Request:
//         Length: 0
//     Response:
//         Length: 4
//         Value:
//             u32: firmware revision

uint32_t rpi_get_revision(void) {
    // todo("get the pi's revision number");
     volatile uint32_t msg[8] __attribute__((aligned(16)));
    // make sure aligned
    assert((unsigned)msg%16 == 0);

    msg[0] = 7*4;         // total size in bytes.
    msg[1] = 0;           // sender: always 0.
    msg[2] = 0x00000001;  // revision tag
    msg[3] = 4;           // total bytes avail for reply
    msg[4] = 0;           // request code [0].
    msg[5] = 0;           // space for 1st word of reply 
    msg[6] = 0;   // end tag

    mbox_send(MBOX_CH, msg);

     // should have value for success: 1<<31
    if(msg[1] != 0x80000000)
		panic("invalid response: got %x\n", msg[1]);

    // high bit should be set and reply size
    assert(msg[4] == ((1<<31) | 4));

    return msg[5];
}

// Get temperature

//     Tag: 0x00030006
//     Request:
//         Length: 4
//         Value:
//             u32: temperature id
//     Response:
//         Length: 8
//         Value:
//             u32: temperature id
//             u32: value


uint32_t rpi_temp_get(void) {
    // todo("get the pi's temperature");
    volatile uint32_t msg[8] __attribute__((aligned(16)));
    // make sure aligned
    assert((unsigned)msg%16 == 0);

    msg[0] = 8*4;         // total size in bytes.
    msg[1] = 0;           // sender: always 0.
    msg[2] = 0x00030006;  // temp tag
    msg[3] = 8;           // total bytes avail for reply
    msg[4] = 0;           // request code [0].
    msg[5] = 0;           // space for 1st word of reply 
    msg[6] = 0;           // space for 2nd word of reply 
    msg[7] = 0;   // end tag

    mbox_send(MBOX_CH, msg);

        // should have value for success: 1<<31
    if(msg[1] != 0x80000000)
		panic("invalid response: got %x\n", msg[1]);

    // high bit should be set and reply size
    assert(msg[4] == ((1<<31) | 8));
    
    return msg[6];
}


    // Tag: 0x00030047
    // Request:
    //     Length: 4
    //     Value:
    //         u32: clock id
    // Response:
    //     Length: 8
    //     Value:
    //         u32: clock id
    //         u32: rate (in Hz)


uint32_t rpi_clock_curhz_get(uint32_t clock) {
    volatile uint32_t msg[8] __attribute__((aligned(16)));
    assert((unsigned)msg % 16 == 0);

    msg[0] = 8*4;          // total size = 8 words = 32 bytes
    msg[1] = 0;            // request
    msg[2] = 0x00030002;   // tag: get clock rate
    msg[3] = 8;            // value buffer size (2 words = 8 bytes)
    msg[4] = 4;            // request length = 1 word
    msg[5] = clock;        // clock id
    msg[6] = 0;            // reply (rate)
    msg[7] = 0;            // end tag

    mbox_send(MBOX_CH, msg);

    if(msg[1] != 0x80000000)
        panic("invalid response");

    assert(msg[4] == ((1<<31) | 8));

    return msg[6];  // clock rate in Hz
}


    // Tag: 0x00030004
    // Request:
    //     Length: 4
    //     Value:
    //         u32: clock id
    // Response:
    //     Length: 8
    //     Value:
    //         u32: clock id
    //         u32: rate (in Hz)


uint32_t rpi_clock_maxhz_get(uint32_t clock) {
    volatile uint32_t msg[8] __attribute__((aligned(16)));
    assert((unsigned)msg % 16 == 0);

    msg[0] = 8*4;          // total size = 8 words = 32 bytes
    msg[1] = 0;            // request
    msg[2] = 0x00030004;   // tag: get clock rate
    msg[3] = 8;            // value buffer size (2 words = 8 bytes)
    msg[4] = 4;            // request length = 1 word
    msg[5] = clock;        // clock id
    msg[6] = 0;            // reply (rate)
    msg[7] = 0;            // end tag

    mbox_send(MBOX_CH, msg);

    if(msg[1] != 0x80000000)
        panic("invalid response");

    assert(msg[4] == ((1<<31) | 8));

    return msg[6];  // clock rate in Hz
}

uint32_t rpi_clock_realhz_get(uint32_t clock) {
    volatile uint32_t msg[8] __attribute__((aligned(16)));
    assert((unsigned)msg % 16 == 0);

    msg[0] = 8*4;          // total size = 8 words = 32 bytes
    msg[1] = 0;            // request
    msg[2] = 0x00030047;   // tag: get clock rate measured 
    msg[3] = 8;            // value buffer size (2 words = 8 bytes)
    msg[4] = 4;            // request length = 1 word
    msg[5] = clock;        // clock id
    msg[6] = 0;            // reply (rate)
    msg[7] = 0;            // end tag

    mbox_send(MBOX_CH, msg);

    if(msg[1] != 0x80000000)
        panic("invalid response");

    assert(msg[4] == ((1<<31) | 8));

    return msg[6];  // clock rate in Hz
}

// Set clock rate

//     Tag: 0x00038002
//     Request:
//         Length: 12
//         Value:
//             u32: clock id
//             u32: rate (in Hz)
//             u32: skip setting turbo
//     Response:
//         Length: 8
//         Value:
//             u32: clock id
//             u32: rate (in Hz)


uint32_t rpi_clock_hz_set(uint32_t clock, uint32_t hz) {
    volatile uint32_t msg[9] __attribute__((aligned(16)));  // need one more word
    assert((unsigned)msg % 16 == 0);

    msg[0] = 9*4;           // total size = 9 words = 36 bytes
    msg[1] = 0;             // request
    msg[2] = 0x00038002;    // tag: set clock rate
    msg[3] = 12;            // value buffer size = 12 bytes = 3 words
    msg[4] = 12;            // request length = 12 bytes
    msg[5] = clock;         // clock id
    msg[6] = hz;            // clock rate in Hz
    msg[7] = 0;             // skip turbo = 0 (allow turbo)
    msg[8] = 0;             // end tag

    mbox_send(MBOX_CH, msg);

    if(msg[1] != 0x80000000)
        panic("invalid response");

    assert(msg[4] == ((1<<31) | 8));   // response length = 8 bytes

    return msg[6];  // rate in Hz
}