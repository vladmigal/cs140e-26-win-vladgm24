// write code in C to check if stack grows up or down.
// suggestion:
//   - local variables are on the stack.
//   - so take the address of a local, call another routine, and
//     compare addresses of one of its local variables to the 
//     original.
//   - make sure you check the machine code make sure the
//     compiler didn't optimize the calls away!
//
//   - bonus: also use inline assembly or a gcc intrinsic to get the
//     stack pointer and compare.
#include "rpi.h"

// other routine
int foo(void) {
    int baz = 3; // local var 2 
    return baz;
}
// main entry to check stack direction
int stack_grows_down(void) {
    int bar = 1; // local var 
    int baz = foo();
    return &baz < &bar;
}

void notmain(void) {
    if(stack_grows_down())
        trace("stack grows down\n");
    else
        trace("stack grows up\n");
}
