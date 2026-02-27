#include "rpi-asm.h"

// from spec this func takes a structure holding the 17 entry array
MK_FN(switchto_user_asm)
    @ b staff_switchto_user_asm
    @ load USER SP/LR
    add r1, r0, #52
    ldm r1, {sp, lr}^
    @ load USER r2-r12
    add r1, r0, #8
    ldm r1, {r2-r12}
    @ point r14 (SVC LR) to the PC/CPSR
    add r14, r0, #60
    @ load the USER r0 and r1
    ldm r0, {r0, r1}
    @ jump using the SVC LR as the pointer
    @ since r14 is banked, USER never sees this pointer!
    rfe r14

@ NOTE:  set <cpsr> using the following instructon so GNU
@ assembler will set all the bits.  get mismatches otherwise
@   msr   cpsr_cxsf, <reg>
MK_FN(switchto_priv_asm)
    @ b staff_switchto_priv_asm
    @ r0 = pointer to the regs[17] array
   @ r0 = pointer to the regs[17] array
    @ 1. Load the target CPSR into a temp register
    ldr r1, [r0, #64]    @ regs[16]
    @ 2. Switch to the target mode bank IMMEDIATELY
    @ We use _cxsf to ensure all flags and control bits are set.
    msr cpsr_cxsf, r1
    prefetch_flush(r12)
    @ assuming hardware sp and lr now refer to the target mode's banked registers.
    @ restore them from the 2 len array (which is still pointed to by r0)
    ldr sp, [r0, #52]    @ regs[13]
    ldr lr, [r0, #56]    @ regs[14]
    @ load r0-r15 to restore all general regs and jump.
    ldm r0, {r0-r15}
    asm_not_reached();

@ void priv_get_sp_lr_asm(uint32_t mode, uint32_t *sp, uint32_t *lr);
@   - assumes caller is at privileged mode [we could check this]
@   - mode in r0
@   - sp pointer in r1
@   - lr pointer in r2
@
MK_FN(priv_get_sp_lr_asm)
    @ b staff_priv_get_sp_lr_asm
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
    asm_not_reached();

@ you'll have to write this, but it should mirror your other save
@ routines.
@
@ void cswitchto_priv_asm(regs_t *old, regs_t *next);
@
@ voluntary context switch: save the current registers in <old>
@ and call the right switchto on <next>
MK_FN(cswitchto_priv_asm)
    @ initially just forward to ours.
    b staff_cswitchto_priv_asm

    @ to implement:
    @ 1. save all the callee regs (just like in your threads library)
    @    into the 17-entry register array we have been using.  note
    @    these have to be at the right offsets.
    @    e.g.:
    @       str r4,  [r0, #(4*4)]  @ r4
    @       str r5,  [r0, #(5*4)]  @ r5
    @       ... etc ...
    @   don't forget the cpsr!


    @ 2. just call the right switch routine: note, we should
    @    *not* reach this location when switching back!
    bl switchto_priv_asm
    asm_not_reached();

@ you'll have to write this, but it should mirror your other save
@ routines.
@
@ void cswitchto_user_asm(regs_t *old, regs_t *next);
@
@ voluntary context switch: save the current registers in <old>
@ and call the right switchto on <next>
MK_FN(cswitchto_user_asm)
    @ initially just forward to ours.
    @ b staff_cswitchto_user_asm

    @ asm_todo("save the registers: identical to <switchto_priv_asm>")
    @ bl switchto_user_asm
    asm_not_reached();
