// broken-lockfree-counter.c
// Intentionally broken "lock-free" increment using check-then-store.
// Your interleaving checker SHOULD find an interleaving where one
// increment is lost (final cnt == 1), causing check() to fail.

#include "check-interleave.h"

// shared counter: volatile prevents compiler from caching/removing accesses.
static volatile unsigned cnt = 0;

/**********************************************************************
 * "Lock-free" but WRONG:
 *   - Reads cnt
 *   - Computes new value
 *   - Writes back
 * Not atomic => lost update possible under interleaving.
 **********************************************************************/
static void broken_inc(void) {
    unsigned old = cnt;      // load
    unsigned newv = old + 1; // compute
    cnt = newv;              // store
}

// A(): can't fail
static void cnt_A(checker_t *c) {
    (void)c;
    broken_inc();
}

// B(): always claims it completes (returns 1)
// This makes the checker treat it like "B always runs to completion",
// but the final state will be wrong for some interleavings.
static int cnt_B(checker_t *c) {
    (void)c;
    broken_inc();
    return 1;
}

static void cnt_init(checker_t *c) {
    (void)c;
    cnt = 0;
}

static int cnt_check(checker_t *c) {
    (void)c;
    // Correct would be 2 if both increments are preserved.
    // Interleaving can produce cnt == 1 (lost update).
    return cnt == 2;
}

checker_t cnt_mk_checker(void) {
    return (struct checker){
        .state = 0,
        .A = cnt_A,
        .B = cnt_B,
        .init = cnt_init,
        .check = cnt_check
    };
}

void notmain(void) {
    enable_cache();

    struct checker c = cnt_mk_checker();

    // This SHOULD fail: check(&c) should return 0 and nerrors > 0.
    if (check(&c))
        panic("check should have failed!\n");
    else
        exit_success("check failed as expected, ntrials=%d, nerrors=%d\n",
                     c.ntrials, c.nerrors);
}
