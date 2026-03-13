// Test: Setup a user mode process and make sure that it can't access kernel memory.
//
// 1. Map kernel regions (heap, stack, device) with no_user (perm_rw_priv).
// 2. Map code segment with perm_ro_user so user can execute.
// 3. Map a user stack region (MB 16) with user_access.
// 4. Switch to user mode and have user code try to read SEG_HEAP.
// 5. Expect permission fault (B4-8, B4-9); handler verifies and reboots.
//
#include "rpi.h"
#include "pt-vm.h"
#include "full-except.h"
#include "memmap-default.h"
#include "switchto.h"
#include "cpsr-util.h"

#include "asm-helpers.h"

static volatile uint32_t expected_fault_addr;
// b4-44: get the fault address from a data abort.
cp_asm_get(cp15_fault_addr, p15, 0, c6, c0, 0)

static void data_abort_handler(regs_t *r) {
    uint32_t fault_addr = cp15_fault_addr_get();

    if (fault_addr != expected_fault_addr)
        panic("permission fault: expected %x, got %x\n",
              expected_fault_addr, fault_addr);

    trace("SUCCESS!: user mode cannot access kernel at %x\n", fault_addr);
    trace("permission fault handled correctly\n");
    clean_reboot();
}

// runs in user mode. attempts to read kernel memory; should fault :)
static void user_try_access_kernel(void) {
    (void)GET32(SEG_HEAP);  // kernel-only region; should trigger permission fault
    panic("user should not reach HEAP that's kernel privilidge\n");
}

static void user_exit(int retv) {
    (void)retv;
    panic("user returned unexpectedly\n");
}

void notmain(void) {
    kmalloc_init_set_start((void*)SEG_HEAP, MB(1));
    full_except_install(0);
    full_except_set_data_abort(data_abort_handler);

    vm_pt_t *pt = vm_pt_alloc(PT_LEVEL1_N);
    vm_mmu_init(dom_bits);
    assert(!mmu_is_enabled());

    // kernel-only: heap, stacks, device (B4-9: AP 0b01 = r/w priv, no user)
    pin_t kern = pin_mk_global(dom_kern, no_user, MEM_uncached);
    pin_t dev  = pin_mk_global(dom_kern, no_user, MEM_device);
    // code segment: user can execute (perm_ro_user) so user_try_access_kernel runs
    pin_t code_user = pin_mk_global(dom_kern, perm_ro_user, MEM_uncached);
    // user stack at MB(16), identity mapped with user r/w
    pin_t user_region = pin_mk_global(dom_kern, user_access, MEM_uncached);

    vm_map_sec(pt, SEG_CODE, SEG_CODE, code_user);
    vm_map_sec(pt, SEG_HEAP, SEG_HEAP, kern);
    vm_map_sec(pt, SEG_STACK, SEG_STACK, kern);
    vm_map_sec(pt, SEG_INT_STACK, SEG_INT_STACK, kern);
    vm_map_sec(pt, SEG_BCM_0, SEG_BCM_0, dev);
    vm_map_sec(pt, SEG_BCM_1, SEG_BCM_1, dev);
    vm_map_sec(pt, SEG_BCM_2, SEG_BCM_2, dev);

    enum { USER_STACK_SEG = MB(16) };
    vm_map_sec(pt, USER_STACK_SEG, USER_STACK_SEG, user_region);

    enum { ASID = 1, PID = 0x140e };
    vm_mmu_switch(pt, PID, ASID);
    mmu_sync_pte_mods();
    vm_mmu_enable();

    trace("switching to user mode, will try to access kernel heap\n");
    expected_fault_addr = SEG_HEAP;

    // user stack: high address in user segment (assuming stack grows down which we proved a while ago)
    uint32_t user_sp = USER_STACK_SEG + MB(1) - 4;

    regs_t r = switchto_mk(
        (uint32_t)user_try_access_kernel,
        (void*)user_sp,
        cpsr_inherit(USER_MODE, cpsr_get()),
        user_exit);

    switchto(&r);
    panic("should not return from switchto\n");
}
