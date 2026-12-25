#include "../src/mission_sm.h"

#include <assert.h>
#include <stdio.h>

static void test_boot_and_nominal(void)
{
    struct mission_sm sm;
    mission_init(&sm);
    assert(sm.mode == MODE_BOOT);
    assert(sm.latched_faults == 0U);

    /* BOOT -> NOMINAL permitted when healthy */
    assert(mission_request_mode(&sm, MODE_NOMINAL, REASON_BOOT_COMPLETE) == MISSION_OK);
    assert(sm.mode == MODE_NOMINAL);
    assert(sm.last_reason == REASON_BOOT_COMPLETE);

    /* NOMINAL -> BOOT forbidden */
    assert(mission_request_mode(&sm, MODE_BOOT, REASON_GROUND_CMD) == MISSION_ERR_FORBIDDEN);
    assert(sm.mode == MODE_NOMINAL);

    /* NOMINAL -> NOMINAL same-state rejected */
    assert(mission_request_mode(&sm, MODE_NOMINAL, REASON_GROUND_CMD) == MISSION_ERR_SAME_STATE);

    printf("[PASS] BOOT -> NOMINAL and forbidden transitions\n");
}

static void test_fault_latch_and_recovery(void)
{
    struct mission_sm sm;
    mission_init(&sm);
    assert(mission_request_mode(&sm, MODE_NOMINAL, REASON_BOOT_COMPLETE) == MISSION_OK);

    /* Critical fault forces autonomous transition to SAFE and latches */
    mission_latch_fault(&sm, FAULT_BIT_OVERHEAT, REASON_FAULT_OVERHEAT);
    assert(sm.mode == MODE_SAFE);
    assert(sm.last_reason == REASON_FAULT_OVERHEAT);
    assert((sm.latched_faults & FAULT_BIT_OVERHEAT) != 0U);

    /* Attempting SAFE -> NOMINAL while fault is latched MUST fail */
    assert(mission_request_mode(&sm, MODE_NOMINAL, REASON_GROUND_CMD) == MISSION_ERR_FAULT_LATCHED);
    assert(sm.mode == MODE_SAFE);

    /* Explicit recovery clears latched faults, allowing SAFE -> NOMINAL */
    mission_clear_faults(&sm);
    assert(sm.latched_faults == 0U);
    assert(mission_request_mode(&sm, MODE_NOMINAL, REASON_GROUND_CMD) == MISSION_OK);
    assert(sm.mode == MODE_NOMINAL);
    assert(sm.last_reason == REASON_GROUND_CMD);

    printf("[PASS] Fault latch forces SAFE, blocks NOMINAL until cleared\n");
}

int main(void)
{
    test_boot_and_nominal();
    test_fault_latch_and_recovery();
    printf("All mission state machine unit tests PASSED.\n");
    return 0;
}
