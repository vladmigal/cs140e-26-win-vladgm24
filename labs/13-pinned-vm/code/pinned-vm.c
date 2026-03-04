// put your code here.
//
#include "rpi.h"
#include "libc/bit-support.h"

// has useful enums and helpers.
#include "vector-base.h"
#include "pinned-vm.h"
#include "mmu.h"
#include "procmap.h"

// generate the _get and _set methods.
// (see asm-helpers.h for the cp_asm macro 
// definition)
// arm1176.pdf: 3-149

static void *null_pt = 0;

// should we have a pinned version?
void domain_access_ctrl_set(uint32_t d) {
    staff_domain_access_ctrl_set(d);
}

// fill this in based on the <1-test-basic-tutorial.c>
// NOTE: 
//    you'll need to allocate an invalid page table
void pin_mmu_init(uint32_t domain_reg) {
    staff_pin_mmu_init(domain_reg);
    return;
}

// do a manual translation in tlb:
//   1. store result in <result>
//   2. return 1 if entry exists, 0 otherwise.
//
// NOTE: mmu must be on (confusing).
int tlb_contains_va(uint32_t *result, uint32_t va) {
    assert(mmu_is_enabled());

    // 3-79
    assert(bits_get(va, 0,2) == 0);
    return staff_tlb_contains_va(result, va);
}
// read/write all tlb regs 
cp_asm(cp15_tlb_lock_idx, p15, 5, c15, c4, 2);
cp_asm(cp15_tlb_lock_va, p15, 5, c15, c5,2);
cp_asm(cp15_tlb_lock_pa, p15, 5, c15, c6,2);
cp_asm(cp15_tlb_lock_attr, p15, 5, c15, c7,2);

// map <va>-><pa> at TLB index <idx> with attributes <e>
void pin_mmu_sec(unsigned idx,  
                uint32_t va, 
                uint32_t pa,
                pin_t e) {

    demand(idx < 8, lockdown index too large);
    // lower 20 bits should be 0.
    demand(bits_get(va, 0, 19) == 0, only handling 1MB sections);
    demand(bits_get(pa, 0, 19) == 0, only handling 1MB sections);

    debug("about to map %x->%x\n", va,pa);
    
    //  these will hold the values you assign for the tlb entries.
    uint32_t x, va_ent, pa_ent, attr;
    cp15_tlb_lock_idx_set(idx);
    // VA Register (Address bits 31:12, Global bit 9)
    va_ent = va;             // Bits 31:20 are address, 19:12 are 0
    va_ent = bits_set(va_ent, 9, 9, e.G); 
    // set ASID for non-global mappings page 3-150 
    if(!e.G) va_ent = bits_set(va_ent, 0, 7, e.asid);
    cp15_tlb_lock_va_set(va_ent);
    // Attributes Register (Domain 10:7, TEX:C:B 5:1)
    attr = 0;
    attr = bits_set(attr, 7, 10, e.dom);
    attr = bits_set(attr, 1, 5, e.mem_attr); // Assuming mem_attr is already [TEX:C:B]
    cp15_tlb_lock_attr_set(attr);
    // PA Register (Address 31:12, Size 7:6, APX 5, AP 2:1, Valid 0)
    pa_ent = pa; 
    pa_ent = bits_set(pa_ent, 6, 7, e.pagesize);    
    // Split AP_perm if it contains APX. 
    // AP is bits 2:1, APX is bit 5 in PA reg 
    // If e.AP_perm is (APX << 2 | AP), then:
    uint32_t ap  = bits_get(e.AP_perm, 0, 1);
    uint32_t apx = bits_get(e.AP_perm, 2, 2);
    pa_ent = bits_set(pa_ent, 1, 2, ap);
    pa_ent = bits_set(pa_ent, 5, 5, apx);
    pa_ent = bits_set(pa_ent, 0, 0, 1);         // SET VALID BIT  
    cp15_tlb_lock_pa_set(pa_ent);

    dev_barrier();    
    prefetch_flush(); 

#if 0
    if((x = lockdown_va_get()) != va_ent)
        panic("lockdown va: expected %x, have %x\n", va_ent,x);
    if((x = lockdown_pa_get()) != pa_ent)
        panic("lockdown pa: expected %x, have %x\n", pa_ent,x);
    if((x = lockdown_attr_get()) != attr)
        panic("lockdown attr: expected %x, have %x\n", attr,x);
#endif
}

// check that <va> is pinned.  
int pin_exists(uint32_t va, int verbose_p) {
    if(!mmu_is_enabled())
        panic("XXX: i think we can only check existence w/ mmu enabled\n");

    uint32_t r;
    if(tlb_contains_va(&r, va)) {
        assert(va == r);
        return 1;
    } else {
        if(verbose_p) 
            output("TLB should have %x: returned %x [reason=%b]\n", 
                va, r, bits_get(r,1,6));
        return 0;
    }
}

// look in test <1-test-basic.c> to see what to do.
// need to set the <asid> before turning VM on and 
// to switch processes.
void pin_set_context(uint32_t asid) {
    // put these back
    // demand(asid > 0 && asid < 64, invalid asid);
    // demand(null_pt, must setup null_pt --- look at tests);

    staff_pin_set_context(asid);
}

void pin_clear(unsigned idx)  {
    staff_pin_clear(idx);
}

void lockdown_print_entry(unsigned idx) {
    panic("make sure to use <trace_nofn> not <trace>\n");
}

void lockdown_print_entries(const char *msg) {
    staff_lockdown_print_entries(msg);
#if 0
    trace("-----  <%s> ----- \n", msg);
    trace("  pinned TLB lockdown entries:\n");

    for(int i = 0; i < 8; i++)
        lockdown_print_entry(i);
    trace("----- ---------------------------------- \n");
#endif
}

