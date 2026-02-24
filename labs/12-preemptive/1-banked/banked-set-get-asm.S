#include "rpi-asm.h"
    
@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
@ get USER banked regs by switching to SYSTEM mode and back.
@ if we switched to USER, we would need to use a system call to 
@ get back.

@ get the USER sp by switching to SYS_MODE 
@ and back.
MK_FN(cps_user_sp_get)
    cps #SYS_MODE
    prefetch_flush(r1);

    @ USER And SYSTEM share the same sp/lr/cpsr
    mov r0, sp

    cps #SUPER_MODE
    prefetch_flush(r1);

    bx lr

@ set the USER sp
@   - as above: use <cpsr> to switch to SYSTEM (SYS_MODE) and back.
MK_FN(cps_user_sp_set)
    @ asm_todo(implement this code)
    cps #SYS_MODE
    prefetch_flush(r1);

    @ set the sp register to the value in r0
    mov sp, r0

    cps #SUPER_MODE
    prefetch_flush(r1);

    bx lr

@ get the USER lr 
@   - as above: use <cpsr> to switch to SYSTEM (SYS_MODE) and back.
MK_FN(cps_user_lr_get)
    @ asm_todo(implement this code)
    cps #SYS_MODE
    prefetch_flush(r1);

    mov r0, lr

    cps #SUPER_MODE
    prefetch_flush(r1);

    bx lr

@ set USER lr 
@   - as above: use <cpsr> -> SYSTEM -> back.
MK_FN(cps_user_lr_set)
    @ asm_todo(implement this code)
    cps #SYS_MODE
    prefetch_flush(r1);

    mov lr, r0

    cps #SUPER_MODE
    prefetch_flush(r1);

    bx lr

@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
@ get USER banked regs by using ldm/stm instructions with the ^
@ modifier.

@ address to a uint32_t word is passed in r0
MK_FN(mem_user_sp_get)
    @ dereference the address held in <r0>
    @ and write the 32-bit result into user
    @ mode <sp> register.
    stm r0, {sp}^
    bx lr

@ address to a uint32_t word is passed in r0
MK_FN(mem_user_sp_set)
    @ asm_todo("implement this using ldm + caret operator")
    ldm r0, {sp}^
    bx lr

@ address to a uint32_t word is passed in r0
MK_FN(mem_user_lr_get)
    @ asm_todo("implement this code");
    stm r0, {lr}^
    bx lr

@ address to a uint32_t word is passed in r0
MK_FN(mem_user_lr_set)
    @ asm_todo("implement this code")
    ldm r0, {lr}^
    bx lr

@ address to an array with two uint32_t words 
@ is passed in r0
MK_FN(mem_user_sp_lr_get)
    @ asm_todo("implement this")
    stm r0, {sp, lr}^
    bx lr

@ address to an array with two uint32_t words 
@ is passed in r0
MK_FN(mem_user_sp_lr_set)
    @ asm_todo("implement this")
    ldm r0, {sp, lr}^
    bx lr

@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
@ switch to a given privileged mode to get banked sp,lr
@
@ void mode_get_lr_sp_asm(mode, &sp, &lr)
@    - mode in r0
@    - address to hold sp in r1
@    - address to hold lr in r2
MK_FN(mode_get_lr_sp_asm)
    @ asm_todo("implement this")
    //   0. record the original mode in a caller reg.
    mrs r3, cpsr
    @ 1. switch to the <mode> using:
//      msr cpsr_c, <mode reg>
    msr cpsr_c, r0
    prefetch_flush(r12)
    //   2. get the SP register and write into the memory pointed
//      to by <sp> 
    str sp, [r1]
    //   3. get the LR register and write into the memory pointed
//      to by <lr> 
    str lr, [r2]
//   4. switch back to the original mode.
    msr cpsr_c, r3
    prefetch_flush(r12)

    bx lr

MK_FN(mode_set_lr_sp_asm)
    @ asm_todo("implement this")
    //   0. record the original mode in a caller reg.
    mrs r3, cpsr
    @ 1. switch to the <mode> using:
    msr cpsr_c, r0
    prefetch_flush(r12)
    //   2. set the SP register to the value in the memory pointed
    //      to by <sp>
    ldr sp, [r1]
    //   3. set the LR register to the value in the memory pointed
    //      to by <lr>
    ldr lr, [r2]
    //   4. switch back to the original mode.
    msr cpsr_c, r3
    prefetch_flush(r12)
    bx lr
