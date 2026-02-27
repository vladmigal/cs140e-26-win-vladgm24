#include "rpi-asm.h"

@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
@ part 1: used by <2-simple-save-test.c>
@

@ terminal syscall: print the registers we have.
syscall_reg_save:
    @ asm_todo("save all 17 registers onto stack: pass pointer to syscall_handler");
    @ asm_not_reached();
    @ save the 16 general registers, and the cpsr in a 17 entry array
    @ assume r0 holds the pointer to the array 
    mov sp, #INT_STACK_ADDR
    @ 17 * 4 = 68 bytes 
    sub sp, sp, #68
    stm sp, {r0-r12}
    @ save User mode SP and User mode LR (the banked registers)
    add r0, sp, #52     @ point r0 to the slot for r13 (13 * 4 = 52)
    stm r0, {sp, lr}^   @ saves User SP and User LR
    @ save the PC (the return address)
    @ for a SWI, the return address is in the supervisor LR.
    str lr, [sp, #60]   @ 15 * 4 = 60
    @ save the CPSR
    mrs r1, spsr
    str r1, [sp, #64]   @ 16 * 4 = 64
    @ pass the pointer to the array (our current sp) to the C func
    mov r0, sp
    bl syscall_handler
    asm_not_reached();

@ use rfe to load <pc> and <cpsr> from the 2 entry
@ array passed in <r0>.
MK_FN(rfe_asm)
    @ asm_todo("pull this from part 1");
    @ copied from part 1 
    mov sp, r0
    rfe sp
    asm_not_reached();

@ for test 1.
.align 5; 
.globl syscall_reg_save_vec
syscall_reg_save_vec:
    b unhandled_reset
    b unhandled_undefined_instruction
    b syscall_reg_save
    b unhandled_prefetch_abort
    b unhandled_data_abort
    b unhandled_interrupt
    asm_not_reached();

@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
@ used by the rest of tests.

@ don't forget to fix lr!
prefetch_reg_save:
    @ asm_todo("save 17 registers onto stack: pass pointer to prefetc_abort_handler");
    @ asm_todo("save all 17 registers onto stack: pass pointer to syscall_handler");
    @ asm_not_reached();
    @ save the 16 general registers, and the cpsr in a 17 entry array
    @ note from TA
    mov sp, #INT_STACK_ADDR
    @ assume r0 holds the pointer to the array 
    @ 17 * 4 = 68 bytes 
    sub lr, lr, #4
    @ allocate space for 17 registers (17 * 4 = 68)
    sub sp, sp, #68
    @ save r0-r12
    stm sp, {r0-r12}
    @ save User-mode SP (r13) and USER LR (r14)
    @ The '^' suffix grabs the User-banked registers.
    add r0, sp, #52     @ Point to regs[13]
    stm r0, {sp, lr}^   @ save USER SP and User LR
    @ save the fixed PC 
    str lr, [sp, #60]   @ 15 * 4 = 60
    @ save CPSR
    @ USER CPSR is in our SPSR.
    mrs r1, spsr
    str r1, [sp, #64]
    @ pass the pointer to the array (our current sp) to the C func
    mov r0, sp          @ Pass the pointer to the 17-register array
    bl prefetch_abort_handler
    asm_not_reached();

.align 5; 
.globl simple_reg_save_restore_vec
simple_reg_save_restore_vec:
    b unhandled_reset
    b unhandled_undefined_instruction
    b unhandled_swi
    b prefetch_reg_save
    b unhandled_data_abort
    b unhandled_interrupt
    asm_not_reached();

@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
@ weak symbols used not all tests define all handlers.

@ so we can compile if they don't provide
.weak syscall_handler
MK_FN(syscall_handler)
    asm_not_reached();

@ so we can compile if they don't provide
.weak prefetch_abort_handler
MK_FN(prefetch_abort_handler)
    asm_not_reached();
