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
// lab15 wanted me to comment dis out 
// void domain_access_ctrl_set(uint32_t d) {
//     staff_domain_access_ctrl_set(d);
// }
enum { L1_NENT = 4096, L1_BYTES = L1_NENT * 4, L1_ALIGN = 1 << 14 };
// random PIN_PID :) 
enum { PIN_PID = 420 };
// fill this in based on the <1-test-basic-tutorial.c>
// NOTE: 
//    you'll need to allocate an invalid page table
void pin_mmu_init(uint32_t domain_reg) {
    // 1) init HW (invalidate tlb/caches, etc.)
    staff_mmu_init();
    // 2) allocate the invalid L1 table (all entries invalid)
    null_pt = kmalloc_aligned(L1_BYTES, L1_ALIGN);
    demand(null_pt, "pin_mmu_init: out of memory");
    demand(((uint32_t)null_pt % L1_ALIGN) == 0, "pin_mmu_init: pt not aligned");

    memset(null_pt, 0, L1_BYTES);
    // 3) set domain access control register
    // staff_domain_access_ctrl_set(domain_reg);
    domain_access_ctrl_set(domain_reg);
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
    demand(asid > 0 && asid < 64, "invalid asid");
    demand(null_pt, "must setup null_pt --- look at tests");
    // lab says to use staff labs
    staff_mmu_set_ctx(PIN_PID, asid, null_pt);
}

void pin_clear(unsigned idx)  {
    staff_pin_clear(idx);
}

void lockdown_print_entry(unsigned idx) {
    // panic("make sure to use <trace_nofn> not <trace>\n");
    trace_nofn("   idx=%d\n", idx);
    // select lockdown slot
    cp15_tlb_lock_idx_set(idx);

    uint32_t va_ent  = cp15_tlb_lock_va_get();
    uint32_t pa_ent  = cp15_tlb_lock_pa_get();
    uint32_t attr_ent= cp15_tlb_lock_attr_get();
    unsigned v = bit_get(pa_ent, 0);

    if(!v) {
        trace_nofn("     [invalid entry %d]\n", idx);
        return;
    }
    // --- VA entry (3-149)
    // address is held in bits [31:12]; for today print “sector number”
    // by shifting by 20 (1MB). This matches the staff output you posted.
    unsigned G = bit_get(va_ent, 9);
    unsigned asid = bits_get(va_ent, 0, 7);
    uint32_t va = (va_ent >> 12);   // 1MB “sector”

    trace_nofn("     va_ent=%x: va=%x|G=%d|ASID=%d\n",
           va_ent, va, G, asid);

    // --- PA entry (3-150)
    uint32_t pa = (pa_ent >> 12); // 1MB “sector”
    unsigned nsa = bit_get(pa_ent, 9);
    unsigned nstid = bits_get(pa_ent, 8, 8);
    unsigned size = bits_get(pa_ent, 6, 7);

    // lab note: "apx" printed is actually APX:AP (3 bits total)
    // APX is bit 5, AP is bits [2:1]
    unsigned apx_ap = (bit_get(pa_ent, 5) << 2) | bits_get(pa_ent, 1, 2);

    trace_nofn("     pa_ent=%x: pa=%x|nsa=%d|nstid=%d|size=%b|apx=%b|v=%d\n",
           pa_ent, pa, nsa, nstid, size, apx_ap, v);

    // --- ATTR entry (ARM1176: 3-151)
    unsigned dom = bits_get(attr_ent, 7, 10);
    unsigned xn = bit_get(attr_ent, 6);
    unsigned tex = bits_get(attr_ent, 3, 5);
    unsigned C = bit_get(attr_ent, 2);
    unsigned B = bit_get(attr_ent, 1);

    trace_nofn("     attr=%x: dom=%d|xn=%d|tex=%b|C=%d|B=%d\n",
               attr_ent, dom, xn, tex, C, B);
}

void lockdown_print_entries(const char *msg) {
    // staff_lockdown_print_entries(msg);
    trace_nofn("-----  <%s> ----- \n", msg);
    trace_nofn("  pinned TLB lockdown entries:\n");
    for(int i = 0; i < 8; i++)
        lockdown_print_entry(i);
    trace_nofn("----- ---------------------------------- \n");
#if 0
    trace("-----  <%s> ----- \n", msg);
    trace("  pinned TLB lockdown entries:\n");

    for(int i = 0; i < 8; i++)
        lockdown_print_entry(i);
    trace("----- ---------------------------------- \n");
#endif
}

