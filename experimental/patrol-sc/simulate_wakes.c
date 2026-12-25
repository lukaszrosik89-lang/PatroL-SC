/* SPDX-License-Identifier: MIT
 * Host-only readiness-opportunity simulation. No camera or device I/O.
 */
#include "schedule.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdint.h>

enum { TRACES=100, DAYS=30, INTERVAL=7200, START=1000000 };
static uint32_t rng;
static uint32_t random32(void) {
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng;
}
static uint32_t uniform(uint32_t n) { return random32()%n; }
typedef struct { unsigned slots, granted; uint64_t delay_sum; } stats;

/* All tolerances use the same synthetic opportunity trace, independent of
 * whether a patrol is granted: no motor/recording duration, energy, or actual
 * wake performance is asserted. PIR opportunities are busy and reset the
 * simulated timer cadence. One decision per wake, no same-wake retry. */
static stats simulate(unsigned tolerance, unsigned busy_pct, unsigned pir_pct) {
    stats result={0};
    for(unsigned trace=0;trace<TRACES;trace++) {
        rng=UINT32_C(0x261225ab) ^ (UINT32_C(0x9e3779b9)*(trace+1));
        const uint64_t first=START + uniform(INTERVAL);
        const uint64_t horizon=START + DAYS*UINT64_C(86400);
        const uint64_t finish=horizon+2700;
        psc_schedule sched={first,INTERVAL,tolerance,20};
        uint64_t last=0, wake=START;
        unsigned sleep_s=300;
        result.slots+=(unsigned)((horizon-first)/INTERVAL+1);
        while(wake<=finish) {
            unsigned delay=3+uniform(23);
            uint64_t observation=wake+delay;
            unsigned awake=delay+5+uniform(31);
            unsigned is_busy=uniform(100)<busy_pct;
            if(wake==START) { /* non-timer power-on, not eligible */
                is_busy=1; awake=60+uniform(121); sleep_s=300;
            }
            psc_observation o={observation,last,1,80,(int)is_busy};
            psc_result r=psc_schedule_decide(sched,o);
            if(r.decision==PSC_READY && r.due_s<=horizon) {
                assert(r.due_s>last && r.due_s<=observation);
                assert(observation-r.due_s<=tolerance);
                last=r.due_s; result.granted++; result.delay_sum+=observation-r.due_s;
            }
            unsigned sleep=(sleep_s-30)+uniform(61);
            uint64_t sleep_start=wake+awake;
            if(uniform(100)<pir_pct) {
                /* PIR interrupts sleep; occupy host for 60-180 seconds.
                 * Deliberately model no eligible decision on this wake. */
                sleep_start+=1+uniform(sleep);
                sleep_start+=60+uniform(121);
                sleep=270+uniform(61);
            }
            wake=sleep_start+sleep;
            sleep_s=900;
        }
    }
    assert(result.granted<=result.slots);
    return result;
}
int main(void) {
    const unsigned tolerances[]={960,1200,1800,2700};
    const unsigned scenarios[][2]={{0,0},{10,5},{30,20},{50,30}};
    printf("Trace opportunities only: %d x %d days, %d-second interval\n",TRACES,DAYS,INTERVAL);
    printf("busy%% pir%% tolerance_s granted slots granted%% mean_delay_s\n");
    for(unsigned i=0;i<sizeof(scenarios)/sizeof(scenarios[0]);i++) {
        unsigned prev=0;
        for(unsigned j=0;j<sizeof(tolerances)/sizeof(tolerances[0]);j++) {
            stats s=simulate(tolerances[j],scenarios[i][0],scenarios[i][1]);
            assert(s.granted>=prev); /* same traces: widening cannot lose a slot */
            prev=s.granted;
            printf("%u %u %u %u %u %.2f %.1f\n",scenarios[i][0],scenarios[i][1],
                tolerances[j],s.granted,s.slots,100.0*s.granted/s.slots,
                s.granted?(double)s.delay_sum/s.granted:0.0);
        }
    }
    return 0;
}
