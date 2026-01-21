// part 1: trace GET32/PUT32 (also: get32, put32).
//
// extension: add a simple log for capturing
//
//  without capture it's unsafe to call during UART operations since infinitely
//  recursive and, also, will mess with the UART state.  
//
//  record the calls in a log (just declare a statically sized array until we get malloc)
//  for later emit by trace_dump()
//
// extension: keep adding more functions!  
//      often it's useful to trace at a higher level, for example, doing 
//      uart_get() vs all the put's/get's it does, since that is easier for
//      a person to descipher.  or, you can do both:
//          -  put a UART_PUTC_START in the log.
//          - record the put/gets as normal.
//          - put a UART_PUTC_STOP in the log.
//  
#include "rpi.h"
#include "trace.h"

// gross that these are not auto-consistent with GET32 in rpi.h
unsigned __wrap_GET32(unsigned addr);
unsigned __real_GET32(unsigned addr);
void __wrap_PUT32(unsigned addr, unsigned val);
void __real_PUT32(unsigned addr, unsigned val);

// simple state machine to track what set of options we're called with.
enum {
    TRACE_OFF = 0,
    TRACE_ON,
    TRACE_SKIP   // if running w/o buffering, stop printing trace
};
static int state = TRACE_OFF;

// start tracing : 
//   <buffer_p> = 0: tells the code to immediately print the 
//                   trace.  
//   <buffer_p> != 0 defers the printing until <trace_stop> is called.
//
//  is an error: if you were already tracing.

#define MAX_TRACE_ENTRIES 10000 

enum trace_entry_type {
    TRACE_PUT32,
    TRACE_GET32
};

struct trace_entry {
    enum trace_entry_type type;
    uint32_t addr;
    uint32_t val;  // value written (PUT32) or read (GET32)
};

// call these to emit so everyone can compare!
static void emit_put32(uint32_t addr, uint32_t val) {
    printk("TRACE:PUT32(%x)=%x\n", addr, val);
}
static void emit_get32(uint32_t addr, uint32_t val) {
    printk("TRACE:GET32(%x)=%x\n", addr, val);
}

static struct trace_entry trace_buf[MAX_TRACE_ENTRIES];
static unsigned trace_log_count = 0;  
static int buffering_mode = 0;  // 1 if buffering, 0 if immediate print

// logs entry to buffer 
static void log_entry(enum trace_entry_type type, uint32_t addr, uint32_t val) {
    if (trace_log_count < MAX_TRACE_ENTRIES) {
        trace_buf[trace_log_count].type = type;
        trace_buf[trace_log_count].addr = addr;
        trace_buf[trace_log_count].val = val;
        trace_log_count++;
    } else {
        panic("trace log buffer overflow!\n");
    }
}


void trace_start(int buffer_p) {
    assert(state == TRACE_OFF);
    state = TRACE_ON;
    buffering_mode = buffer_p;
} 

// stop tracing
//  - error: if you were not already tracing.
void trace_stop(void) {
    assert(state == TRACE_ON);
    state = TRACE_OFF;
    if (buffering_mode) {
        // dump the log
        for (unsigned i = 0; i < trace_log_count; i++) {
            struct trace_entry *e = &trace_buf[i];
            switch (e->type) {
                case TRACE_PUT32:
                    emit_put32(e->addr, e->val);
                    break;
                case TRACE_GET32:
                    emit_get32(e->addr, e->val);
                    break;
                default:
                    // should never happen but copied pattern from earlier in the lab; 
                    panic("bad trace entry type %d\n", e->type);
            }
        }
        trace_log_count = 0; // reset for next time
    }
    // we would print things out if output was being buffered.
}

// NOTE: you will also have to implement wrappers for get32 and
// put32.


// the linker will change all calls to GET32 to call __wrap_GET32
void __wrap_PUT32(unsigned addr, unsigned val) {
    // XXX: implement this function!
    __real_PUT32(addr, val);
  
    if (state != TRACE_ON) {
        return;
    } else if (buffering_mode) {
        log_entry(TRACE_PUT32, addr, val);
        return;
    } else {
        state = TRACE_SKIP; 
        emit_put32(addr, val);
        state = TRACE_ON;
        return;
    }
}

// the linker will change all calls to GET32 to call __wrap_GET32
unsigned __wrap_GET32(unsigned addr) {
    unsigned v = 0;
    // implement this function!
    // unimplemented();
    v = __real_GET32(addr);
    // run normally 
    if (state != TRACE_ON) {
        return v;
    } else if (buffering_mode) { // add to buffer 
        log_entry(TRACE_GET32, addr, v);
        return v;
    } else {
        state = TRACE_SKIP; 
        emit_get32(addr, v);
        state = TRACE_ON;
        return v;
    }
}
