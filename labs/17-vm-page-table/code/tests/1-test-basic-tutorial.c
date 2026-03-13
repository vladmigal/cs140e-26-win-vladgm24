// complete working example of trivial vm:
//  1. identity map the kernel (code, heap, kernel stack, 
//     exception stack, device memory) using 1MB segments.
//  2. turn VM on/off making sure we can print.
//  3. with VM on, write to an unmapped address and make sure we 
//     get a fault.
//
//  uses vm_* page table routines (pt-vm.h).
//  page numbers: "B" = armv6 pdf, numbers = arm1176 pdf
#include "rpi.h"
#include "pt-vm.h"
#include "full-except.h"
#include "memmap-default.h"

// used to store the illegal address we will write.
static volatile uint32_t illegal_addr;

// macros to generate inline assembly routines.  recall
// we've used these for the debug lab, etc.
#include "asm-helpers.h"

// b4-44: get the fault address from a data abort.
cp_asm_get(cp15_fault_addr, p15, 0, c6, c0, 0)

// a trivial data abort handler that checks that we 
// faulted on the address that we expected.
//   - note: bad form that we don't actually check 
//     that its a data abort.
static void data_abort_handler(regs_t *r) {
    uint32_t fault_addr;

#if 0
    // b4-44
    // alternatively you can use the inline assembly raw.
    // can be harder to debug.
    asm volatile("MRC p15, 0, %0, c6, c0, 0" : "=r" (fault_addr));
#else
    fault_addr = cp15_fault_addr_get();
#endif

    // make sure we faulted on the address that should be accessed.
    if(fault_addr != illegal_addr)
        panic("illegal fault!  expected %x, got %x\n",
            illegal_addr, fault_addr);
    else
        trace("SUCCESS!: got a fault on address=%x\n", fault_addr);

    // done with test.
    trace("all done: going to reboot\n");
    clean_reboot();
}

void notmain(void) { 
    // ******************************************************
    // 1. one-time initialization.
    //   - create an empty page table (to catch errors).
    //   - setup exception handlers.
    //   - compute permissions for no-user-access.

    // initialize the heap.  as stated above,
    // starts at 1MB, and is 1MB big.
    kmalloc_init_set_start((void*)SEG_HEAP, MB(1));

    // sanity check: entire process fits in first 1MB segment.
    assert((uint32_t)__prog_end__ < SEG_CODE + MB(1));
    assert((uint32_t)__code_start__ >= SEG_CODE);

    // setup a data abort handler (just like last lab).
    full_except_install(0);
    full_except_set_data_abort(data_abort_handler);

    // allocate level 1 page table.
    vm_pt_t *pt = vm_pt_alloc(PT_LEVEL1_N);

    // initialize everything, after bootup.
    // <mmu.h>
    vm_mmu_init(dom_no_access);


    // in <mmu.h>: checks cp15 control reg 1.
    //  - will implement in next vm lab.
    assert(!mmu_is_enabled());

    // no_user, dom_kern from <memmap-default.h>

    // attribute for device memory (see <pin.h>).  this
    // is needed for device mappings:
    //   - permissions: kernel domain, no user access, 
    //   - memory rules: strongly ordered, not shared.
    //     see <mem-attr.h> for <MEM_device>
    pin_t dev  = pin_mk_global(dom_kern, no_user, MEM_device);

    // attribute for kernel memory (see <pin.h>)
    //   - protection: same as device; we don't want the
    //     user to read/write it.
    //   - memory rules: uncached access.  you can start
    //     messing with this for speed, though have to 
    //     do cache coherency maintance
    pin_t kern = pin_mk_global(dom_kern, no_user, MEM_uncached);

    // Q1: if you uncomment this, what happens / why?
    // kern = pin_mk_global(dom_kern, perm_ro_priv, MEM_uncached);

    // ******************************************************
    // 2. map the process's memory.  We use the enums
    //    above that define where everything is.



    // identity map all segments (1MB sections) in page table.
    vm_map_sec(pt , SEG_CODE, SEG_CODE, kern);
    vm_map_sec(pt, SEG_HEAP, SEG_HEAP, kern); 
    // Q2: if you comment this out, what happens?
    vm_map_sec(pt, SEG_STACK, SEG_STACK, kern); 
    // Q3: if you comment this out, what happens?
    vm_map_sec(pt, SEG_INT_STACK, SEG_INT_STACK, kern); 

    // map all device memory to itself.  ("identity map")
    vm_map_sec(pt, SEG_BCM_0, SEG_BCM_0, dev); 
    vm_map_sec(pt, SEG_BCM_1, SEG_BCM_1, dev); 
    vm_map_sec(pt, SEG_BCM_2, SEG_BCM_2, dev); 

    // ******************************************************
    // 3. setup virtual address context.
    //  - domain permissions.
    //  - page table, asid, pid.

    // b4-42: give permissions for all domains.
    // Q4: if you set this to ~0, what happens w.r.t. Q1?
    // Q5: if you set this to 0, what happens?
    domain_access_ctrl_set(DOM_client << dom_kern*2); 

    // set address space id, page table, and pid.
    //  - <pid> ignored by hw, just for os bookkeeping.
    //  - <asid> doesn't matter here b/c all entries are global.
    enum { ASID = 1, PID = 128 };
    vm_mmu_switch(pt, PID, ASID);

    // sync page table modifications before enabling MMU (lab 15).
    mmu_sync_pte_mods();

    // ******************************************************
    // 4. turn MMU on/off, checking that it worked.
    trace("about to enable\n");
    for(int i = 0; i < 10; i++) {
        // mmu_enable()
        vm_mmu_enable();

        if(mmu_is_enabled())
            trace("MMU ON: hello from virtual memory!  cnt=%d\n", i);
        else
            panic("MMU is not on?\n");

        vm_mmu_disable();
        trace("MMU is off!\n");
    }

    // ******************************************************
    // 5. setup exception handling and make sure we get a fault.
    // 
    //    you should make a copy of this test case, and 

    // we write to an address we know is unmapped so we get
    // a fault.
    illegal_addr = SEG_ILLEGAL;

    // this <PUT32> should "work" since vm is off.
    assert(!mmu_is_enabled());
    PUT32(illegal_addr, 0xdeadbeef);
    trace("we wrote without vm: got %x\n", GET32(illegal_addr));
    assert(GET32(illegal_addr) == 0xdeadbeef);

    // now try with MMU on: expect data abort (translation fault).
    vm_mmu_enable();
    output("about to write to <%x>\n", illegal_addr);
    // this <PUT32> should cause a data_abort.
    PUT32(illegal_addr, 0xdeadbeef);
    panic("should not reach here\n");
}
