#include "rpi.h"

// coppied most code from part 2 
void notmain(void) {
    enum { led1 = 20, led2 = 27, led3 = 47 };

    gpio_set_output(led1);
    gpio_set_output(led2);
    gpio_set_output(led3);

    while(1) {
        // all LEDs on in unison
        gpio_set_on(led1);
        gpio_set_on(led2);
        gpio_set_off(led3);

        delay_cycles(3000000);
        // all LEDs off in unison
        gpio_set_off(led1);
        gpio_set_off(led2);
        gpio_set_on(led3);

        delay_cycles(3000000);
    }
}
