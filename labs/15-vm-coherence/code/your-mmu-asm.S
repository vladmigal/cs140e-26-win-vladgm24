@ Must carefully read B2 of the armv6 manual.  You cannot rely on "well it
@ worked on my test case": mistakes cause stale data, which may or may not
@ show up in your test case (likely not) despite being wildly broken.
@
@ Note: Rd is allegedly a read-only parameter to these instructions, but
@ the manual says SBZ (should be zero).  I think (and the linux source seems
@ to think) that this means we have to explicitly set it to 0.  Not setting
@ Rd=0 is an easy mistake to make.  Perhaps is worth building in (Linux does
@ not, but) --- the cost of an extra mov is negligible given our other 
@ overheads.
@
@ Alot of people put these instructions in inline assembly, wrapped up by 
@ function calls (e.g., cs107e's MMU code).  This practice is dangerous. 
@ For example, if you are flushing caches, you cannot be sure that the 
@ function return, etc does not then reload them, esp w.r.t. the BTB.  I 
@ think the only safe approach is to put directly in assembly so you are 
@ guaranteed no branch, indirect jump, load/store happens in between.
@
@ A lot of MMU code out there appears pretty broken b/c they don't do enough
@ flushing operations and/or rely on gcc code generation to not do the above.

#include "rpi-asm.h"
#include "armv6-coprocessor-asm.h"


@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@@
@ many page numbers are in 
@    armv6-coprocessor-asm.h
@ and the other armv6-*.h files

// just read the cache type: use C code to figure out if it is unified
// b6-13, b6-14
MK_FN(get_cache_type)
    asm_not_implemented()
    bx lr

// void reset(void)
// clear the dcache, icache, tlbs
MK_FN(mmu_reset)
    @ b staff_mmu_reset
    @ asm_not_implemented()
    @ staff code says interrupts need to be disabled
    @ we set R0 because it is callee-saved, so it won't get clobbered by the code we call 
    @ Aditya said engler said to set it to 0, idk why 
    mov r0, #0
    @ invalidate all caches 
    INV_ALL_CACHES(r0) @ this clears dcache and icache 
    @ invalidate the TLB , need to do this after inv_all_caches since tlb can hold addresses for each cache
    INV_TLB(r0)
    @ do we need a DSB here?
    DSB(r0)
    @ flush the prefetch buffer 
    PREFETCH_FLUSH(r0)
    bx lr

// void cp15_domain_ctrl_wr(uint32_t dom_reg);
// NOTE:
//   - definitely need to do prefetch flush 
//   - I don't *think* we need the full cp15 sync: flush_btb, 
//     dsb, prefetch flush.
MK_FN(cp15_domain_ctrl_wr)
    @ b staff_cp15_domain_ctrl_wr
    @ asm_not_implemented()
    @ write the value in r0 to the Domain Access Control Register
    DOMAIN_CTRL_WR(r0)
    @ mandatory syn we must flush the prefetch buffer because instructions 
    @ currently being "pre-fetched" might have different 
    @ permissions under the new domain rules.
    mov r1, #0
    PREFETCH_FLUSH(r1)
    bx lr

// void cp15_set_procid_ttbr0(uint32_t proc_and_asid, fld_t *pt);
// sequence from b2-25
@ Change ASID to 0
@ PrefetchFlush
@ Change Translation Table Base Register
@ PrefetchFlush
@ Change ASID to new value
MK_FN(cp15_set_procid_ttbr0)
    @ b staff_cp15_set_procid_ttbr0
    @ ASID is int the first 8 bits
    @ asm_not_implemented()
    mov r2, #0
    ASID_SET(r2) @ set ASID to 0 since we're synching the ASID and TLB reg 
    FLUSH_BTB(r2)
    PREFETCH_FLUSH(r2)
    @ change Translation Table Base Register (TTBR0) assuming 0 from func name :)
    @ we use the pointer passed in r1 (2nd param)
    TTBR0_SET(r1)  
    TTBR1_SET(r2) 
    TTBR_BASE_CTRL_WR(r2)
    FLUSH_BTB(r2)
    PREFETCH_FLUSH(r2)
    @ cange ASID to the new value
    @ we use the combined PID/ASID passed in r0 (1st param)
    ASID_SET(r0)       
    FLUSH_BTB(r2)     
    PREFETCH_FLUSH(r2)
    bx lr

// void mmu_disable_set_asm(cp15_ctrl_reg1_t c);
MK_FN(mmu_disable_set_asm)
    @ b staff_mmu_disable_set_asm

    @ note: this piece of code is mapped into the same place in both
    @ MMU-enabled and MMU-disabled so BTB and Prefetch entries work identically
    @ to both MMU-enable and disable.   Without this requirement I believe is
    @ very hard to get right (perhaps impossible?) since we cannot flush
    @ the BTB and prefetch and switch MMU on/off atomically.  thus, would
    @ flush, but instructions could get fetched before we could disable,
    @ defeating the purpose.
    @ Disable the data cache by clearing bit 2 in the control register
    @ spec says i can do this b4 disabling MMU 
    CONTROL_REG1_RD(r2) @ read the control register into r2
    mov r1, #1           @ load the value 1 into R1
    lsl r1, r1, #2        @ left shift R1 by 2 bits to create a mask for bit 2
    bic r2, r2, r1
    CONTROL_REG1_WR(r2) @ write the modified control register back to disable D-cache
    mov r1, #0
    PREFETCH_FLUSH(r1) 

    CLEAN_INV_DCACHE(r1)
    DSB(r1) @ ensure dcache is clean and invalidated before we disable the MMU

    @ test passes in the 0 bit 
    CONTROL_REG1_WR(r0)
    PREFETCH_FLUSH(r1)
    INV_ICACHE(r1)
    DSB(r1)
    @ test reenables the data cache 
    FLUSH_BTB(r1) 
    PREFETCH_FLUSH(r1)
    @ asm_not_implemented()
    bx lr

// void mmu_enable_set_asm(cp15_ctrl_reg1_t c);
MK_FN(mmu_enable_set_asm)
    // 1. program all the relevant cp15 registers of the current world 

    // 2. program first-level and second-level page tables as required 

    // 3. disable and invalidate the instruction cache for the corresponding world 

    // 4. enable the mmu by setting bit 0 in the cp15 control register 
    @ b staff_mmu_enable_set_asm
    @ asm_not_implemented()
    @ TA said to just touch c, assume c is in r0 like all quarter
    CONTROL_REG1_RD(r2) @ wer're going to use the rmw pattern 
    @ this actually invalidates the data cache 
    @ disable the icache first use BIC to set bit 12 to 0 
    mov r1, #1           @ Load the value 1 into R1
    lsl r1, r1, #12       @ Left shift R1 by 12 bits
    bic r2, r2, r1       @ Clear bit 12 in R2 (disable I-cache)
    CONTROL_REG1_WR(r2)
    mov r1, #0
    PREFETCH_FLUSH(r1) @ we modified the prefetch flush 
    @ set r1 as as scrach register for the caches 
    @ invalidate the icache
    INV_ICACHE(r1)
    DSB(r1) @ this actuall ensures icache is invalidated 
    @ assume r0 (like in test already set bit 0 to 1 for you)
    CONTROL_REG1_WR(r0)
    @ PREFETCH_FLUSH(r1) @ changed cp15 
    @ (B2-24) any change to cp15 requires a prefetch flush 
    @ forces the CPU to re-fetch instructions using the new MMU translations.
    PREFETCH_FLUSH(r1)
    FLUSH_BTB(r1) 
    @ flushing prefetch buffer requires flush
    PREFETCH_FLUSH(r1)
    bx lr

@ from page B2-23   
@ STR rx, [Page table entry] ;
@ Clean line [Page table entry]
@ DSB ; ensures visibility of the data cleaned from the D Cache
@ Invalidate TLB entry by MVA [page address]
@ Invalidate BTB
@ DSB ; ensure completion of the Invalidate TLB
@ PrefetchFlush
MK_FN(mmu_sync_pte_mods)
    @ b staff_mmu_sync_pte_mods
    @ engler defined this function with no params
    @ so i'm assuming we just clean the entire dcache 
    mov r0, #0
    CLEAN_INV_DCACHE(r0)
    INV_ICACHE(r0)
    DSB(r0)
    INV_TLB(r0)
    FLUSH_BTB(r0)
    DSB(r0)
    PREFETCH_FLUSH(r0)
    
    @ asm_not_implemented()
    bx lr
// page B4-39 
MK_FN(cp15_ctrl_reg1_rd)
    mrc p15, 0, r0, c1, c0, 0
    bx lr