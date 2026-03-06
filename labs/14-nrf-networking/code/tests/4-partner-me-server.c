// Write a test that will ping pong packets between your pi and your partner. 
// Their RX address should be the TX address you send to and vice-versa. 
// If you the ping-pong test note it flips addresses internally, so you'll have to change this.
#include "nrf-test.h"
enum { ntrial = 100, timeout_usec = 1000000 };

void notmain(void) { 
    kmalloc_init_mb(1);
    // i am the server 
    nrf_t *nic = server_mk_ack(server_addr, nrf_default_nbytes);   
    nrf_stat_start(nic);

    for (unsigned i = 0; i < ntrial; i++) {
        uint32_t val = i;
        nrf_send_ack(nic, client_addr, &val, nrf_default_nbytes);   // send to partner
        uint32_t reply;
        if (nrf_read_exact_timeout(nic, &reply, nrf_default_nbytes, timeout_usec) == nrf_default_nbytes)
            trace("got reply %u\n", reply);
        else
            trace("timeout\n");
    }
    nrf_stat_print(nic, "server done");
}