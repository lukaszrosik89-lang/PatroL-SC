/* SPDX-License-Identifier: MIT */
#include "schedule.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
static unsigned checks;
static void check(psc_schedule s, psc_observation o, psc_decision d, uint64_t due)
{
    psc_result r = psc_schedule_decide(s, o);
    assert(r.decision == d);
    assert(r.due_s == due);
    ++checks;
}

int main(void)
{
    const psc_schedule s = { 100000, 7200, 960, 20 };
    psc_observation o = { 99999, 0, 1, 60, 0 };
    check(s,o,PSC_WAIT,0);
    o.now_s=100000; check(s,o,PSC_READY,100000);
    o.now_s=100900; check(s,o,PSC_READY,100000);
    o.now_s=100960; check(s,o,PSC_READY,100000);
    o.now_s=100961; check(s,o,PSC_EXPIRED,100000);
    o.now_s=100020; o.clock_valid=0; check(s,o,PSC_CLOCK_UNKNOWN,0);
    o.clock_valid=1; o.battery_pct=-1; check(s,o,PSC_BATTERY_UNKNOWN,100000);
    o.battery_pct=101; check(s,o,PSC_BATTERY_UNKNOWN,100000);
    o.battery_pct=19; check(s,o,PSC_LOW_BATTERY,100000);
    o.battery_pct=20; check(s,o,PSC_READY,100000);
    o.busy=1; check(s,o,PSC_BUSY,100000);
    o.busy=0; o.last_reserved_due_s=100000; check(s,o,PSC_WAIT,100000);
    o.now_s=107201; check(s,o,PSC_READY,107200);
    o.last_reserved_due_s=107200; o.now_s=100010; check(s,o,PSC_WAIT,100000);
    o.now_s=114401; check(s,o,PSC_READY,114400);
    o.last_reserved_due_s=0; o.now_s=121601; check(s,o,PSC_READY,121600);
    o.now_s=0; check(s,o,PSC_CLOCK_UNKNOWN,0);
    psc_schedule bad=s; bad.interval_s=0; check(bad,o,PSC_INVALID,0);
    bad=s; bad.grace_s=s.interval_s; check(bad,o,PSC_INVALID,0);
    bad=s; bad.first_due_s=0; check(bad,o,PSC_INVALID,0);
    bad=s; bad.min_battery_pct=101; check(bad,o,PSC_INVALID,0);
    psc_schedule edge={UINT64_MAX-100,10,5,20};
    o.now_s=UINT64_MAX; check(edge,o,PSC_READY,UINT64_MAX);
    edge.first_due_s=UINT64_MAX-99; check(edge,o,PSC_EXPIRED,UINT64_MAX-9);
    /* 200 independent deterministic traces: timer jitter, reboots,
     * motion, low battery, missed slots and clock rollback.
     * Reserve each ready slot before simulated execution. */
    uint32_t rng=77943;
    for(unsigned trace=0;trace<200;++trace) {
        psc_observation t={100000,0,1,80,0};
        uint64_t reserved=0;
        for(unsigned i=0;i<200;++i) {
            rng=rng*1664525u+1013904223u;
            t.now_s+=300+(rng%660);
            t.battery_pct=(int)(rng%110)-5;
            t.clock_valid=(rng%29)!=0;
            t.busy=(rng%7)==0;
            t.last_reserved_due_s=reserved;
            const psc_result r=psc_schedule_decide(s,t);
            if(r.decision==PSC_READY) {
                assert(t.clock_valid && t.battery_pct>=20 && t.battery_pct<=100 && !t.busy);
                assert(r.due_s>reserved && r.due_s<=t.now_s && t.now_s-r.due_s<=s.grace_s);
                assert((r.due_s-s.first_due_s)%s.interval_s==0);
                reserved=r.due_s;
                /* Re-evaluation after a simulated restart is not ready. */
                t.last_reserved_due_s=reserved;
                assert(psc_schedule_decide(s,t).decision==PSC_WAIT);
            }
            if(i%11==0 && t.now_s>=s.first_due_s+250)
                t.now_s-=250;
        }
    }
    printf("schedule: %u boundary checks plus 40,000 trace decisions passed\n", checks);
    return 0;
}
