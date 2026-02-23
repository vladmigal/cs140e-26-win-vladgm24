// engler: starter code for simple A() B() interleaving checker.
// shows
//   1. how to call the routines.
//   2. how to run code in single step mode.
//
// you'll have to rewrite some of the code to do the actual switching
// of A->B.
#include "check-interleave.h"
#include "full-except.h"
#include "pi-sys-lock.h"

// used to communicate with the breakpoint handler.
static volatile checker_t *checker = 0;

int brk_verbose_p = 0;

static void A_terminated(uint32_t ret);

// static inline int sys_lock_try(volatile int *l) {
//         // in rpi-inline-asm.h
//         uint32_t cpsr = cpsr_get();
        
//         // libpi/include/cpsr-util.h
//         if(mode_get(cpsr) == USER_MODE)
//             return syscall_invoke_asm(SYS_TRYLOCK, l);
//         else
//             // todo("just call the trylock directly\n");
// }

// invoked from user level:
//   syscall(sysnum, arg0, arg1, ...)
//
//   - sysnum number is in r->reg[0];
//   - arg0 of the call is in r->reg[1];
//   - arg1 of the call is in r->reg[2];
//   - arg2 of the call is in r->reg[3];
// we don't handle more arguments.
static int syscall_handler_full(regs_t *r) {
  assert(mode_get(cpsr_get()) == SUPER_MODE);

  // we store the first syscall argument in r1
  uint32_t arg0 = r->regs[1];
  uint32_t sys_num = r->regs[0];

  // pc = address of instruction right after
  // the system call.
  uint32_t pc = r->regs[15];

  switch (sys_num) {
  case SYS_RESUME:
    // used to do a context switch from user->privileged.
    switchto((void *)arg0);
    panic("not reached\n");
  case SYS_TRYLOCK:
  return sys_lock_try((volatile int *)arg0);
    // panic("not handling yet\n");

  case SYS_TEST:
    printk("running empty syscall with arg=%d\n", arg0);
    return SYS_TEST;
  default:
    panic("illegal system call = %d, pc=%x, arg0=%d!\n", sys_num, pc, arg0);
  }
}

// called on each single step exception:
// if we have run switch_on_inst_n instructions then:
//  1. run B().
//     - if B() succeeds, then run the rest of A() to completion.
//     - if B() returns 0, it couldn't complete w current state:
//       resume A() and switch on next instruction.
static void single_step_handler_full(regs_t *r) {
  // assume we only get breakpoint faults.
  if (!brkpt_fault_p())
    panic("impossible: should get no other faults\n");

  // r0 is in r->regs[0], r1 is in r->regs[1], ...
  uint32_t pc = r->regs[15];
  uint32_t n = ++checker->inst_count;

  if (n == checker->switch_on_inst_n) {
    brkpt_mismatch_stop();
    uint32_t ret = checker->B((void*)checker);
    // If it returns 0 (fails), then you need to retry on the next instruction,
    // otherwise you're done so disable single stepping and jump back to the
    // trapping instruction.
    if (ret == 0) {
        brkpt_mismatch_start();
        brkpt_mismatch_set(pc);
        switchto(r);
    } else {
        // resume A without single stepping
      checker->switched_p = 1;
      switchto(r);
    }
  } else if (n < checker->switch_on_inst_n) { 
    // then just continue single-stepping the original thread.
    brkpt_mismatch_set(pc);
    switchto(r);
  } else {
    // this will happen only if B() has returned 0 (failed to make progress) and you have retried A() past the initial target in switch_on_inst_n.
    // try B() at this instruction by copying the first condition 
    brkpt_mismatch_stop();
    uint32_t ret = checker->B((void*)checker);
    if (ret == 0) {
        brkpt_mismatch_start();
        brkpt_mismatch_set(pc);
        switchto(r);
    } else {
        switchto(r);
    }
  }

  output("single-step handler: inst=%d: A:pc=%x\n", n, pc);

  // recall: the weird way single step works: run the instruction
  // at address <pc>, by setting up a mismatch fault for any other
  // <pc> value.
  brkpt_mismatch_set(pc);
  // switch to back.
  switchto(r);
}

// registers saved when we started: recall similar in <rpi-thread.c>
static regs_t start_regs;

// this is called when A() returns: assumes you are at user level.
// switch back to <start_regs>
static void A_terminated(uint32_t ret) {
  uint32_t cpsr = mode_get(cpsr_get());
  if (cpsr != USER_MODE)
    panic("should be at USER, at <%s> mode\n", mode_str(cpsr));

  // put whatever A() returned into r0 position.
  start_regs.regs[0] = ret;
  sys_switchto(&start_regs);
}

// run routine <c->A()> at user level by making a stack,
// switching into it
static uint32_t run_A_at_userlevel(checker_t *c) {
  // 1. get current cpsr and change mode to USER_MODE.
  // this will preserve any interrupt flags etc.
  uint32_t cpsr_cur = cpsr_get();
  assert(mode_get(cpsr_cur) == SUPER_MODE);
  uint32_t cpsr_A = mode_set(cpsr_cur, USER_MODE);

  // 2. setup the registers.

  // allocate stack on our main stack.  grows down.
  enum { N = 8192 };
  uint64_t stack[N];

  // initialize the thread block for <A>.
  // see <switchto.h>
  regs_t r = {
      // start running A.
      .regs[REGS_PC] = (uint32_t)c->A,
      // the first argument to A()
      .regs[REGS_R0] = (uint32_t)c,

      // stack pointer register
      .regs[REGS_SP] = (uint32_t)&stack[N],
      // the cpsr to use when running A()
      .regs[REGS_CPSR] = cpsr_A,

      // hack: setup registers so that when A() is done
      // and returns will jump to <A_terminated> by
      // setting the LR register to <A_terminated>.
      .regs[REGS_LR] = (uint32_t)A_terminated,
  };

  // 3. turn on mismatching
  brkpt_mismatch_start();

  // 4. context switch to <r> and save current execution
  // state in <start_regs> [similar to <rpi-thread.c>
  // when we started the threads package.
  switchto_cswitch(&start_regs, &r);

  // 5. At this point A() finished execution.   We got
  // here from A_terminated():switchto(&start_regs)

  // 6. turn off mismatch (single step)
  brkpt_mismatch_stop();

  // 7. return back to the checking loop.
  return start_regs.regs[0];
}

// <c> has pointers to four routines:
//  1. A(), B(): the two routines to check.
//  2. init(): initialize A() B() state.
//  3. check(): called after A()B() and returns 1 if checks out.
int check(checker_t *c) {
  // install exception handlers for
  // (1) system calls
  // (2) prefetch abort (single stepping exception is a type
  //     of prefetch fault)
  //
  // install is idempotent if already there.
  full_except_install(0);
  full_except_set_syscall(syscall_handler_full);
  full_except_set_prefetch(single_step_handler_full);

  // show how to the interface works by testing
  // A(),B() sequentially multiple times.
  //
  // if the code is non-deterministic, or the init / check
  // routines are busted, this can detect it.
  //
  // if AB commuted, we could also check BA but this won't be
  // true in general.
  for (int i = 0; i < 10; i++) {
    // 1.  initialize the state.
    c->init(c);
    // 2. run A()
    c->A(c);
    // 3. run B(): currently require that can't fail given that
    //    A() ran.
    if (!c->B(c))
      panic("B should not fail\n");
    // 4. check that the state passes.
    if (!c->check(c))
      panic("check failed sequentially: code is broken\n");
  }

  // shows how to run code with single stepping: do the same sequential
  // checking but run A() in single step mode:
  // should still pass (obviously)
  checker = c;
  for (int i = 0; i < 10; i++) {
    c->init(c);
    // never switch to B during this phase, just single-step A to completion
    // reset the state on each loop 
    c->switch_on_inst_n = (unsigned)-1;
    c->inst_count = 0;
    run_A_at_userlevel(c);
    if (!c->B(c))
      panic("B should not fail\n");
    if (!c->check(c))
      panic("check failed sequentially: code is broken\n");
  }

  //******************************************************************
  // this is what you build: check that A(),B() code works
  // with one context switch for each possible instruction in
  // A()
  // loop through 1 instruction in A(), switch to B(), run B() to complete, run 2
  // instructions in A(), switch to B(), run B() to complete, ...
  // checker = c;
  for (unsigned i = 1; ; i++) {
      c->init(c);
      c->switch_on_inst_n = i; // loops through each instrucion in A()
      c->inst_count = 0;
      c->switched_p = 0;
      c->ntrials++;


      run_A_at_userlevel(c);   // A single-stepped, switches to B at inst i, then finishes A

      if (!c->switched_p)
          break;   // A had fewer than i instructions, no switch happened

      if (!c->check(c)) {
          c->nerrors++;
        printk("ERROR: check failed when switched on address  instructions\n");
      }
          
      if (!c->switched_p)
          break;   // A had fewer than i instructions, no switch happened
  }
  return c->nerrors == 0 ? 1 : 0;

  // for(int i = 0; ; i++) {
  //   int switched_p = 0;
  //   c->init(c);

  // }
  //
  // for(int i = 0; ; i++) {
      // int switched_p = 0;
  //     c->init(c);
  //     c->switch_on_inst_n = (unsigned)-1;
      //  c->init();
      //  run c->A() in single step for i instructions.
  
      //  single step handler:
      //      if this is the ith instruction
      //          call B().
      //          if B() returned 1 (B() could run)
      //              switched_p = 1;
      //             //  finish A() without single stepping
      //          else
      //              run A() one more another instruction and try B()
  
      //  checker:  when done running A(),B():
      //      c->check()
      //      if(!switched_p)
      //          break;
  //  }
  //
  //  return 0 if there were errors.
//   todo("implement true interleaving!\n");

  return 1;
}
