/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "journal.h"
#include "journal_posix.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
static unsigned checks;
#define CHECK(x) do { assert(x); ++checks; } while(0)
typedef struct {
    uint8_t bytes[PSC_JOURNAL_BYTES]; int present; int failure; int bad_load;
    unsigned commits;
    int archived, archive_failure;
    uint8_t old[PSC_JOURNAL_BYTES];
} fake_disk;
static int load(fake_disk *d,uint8_t out[PSC_JOURNAL_BYTES]) {
    if(d->bad_load) return -1;
    if(!d->present) return 1;
    memcpy(out,d->bytes,PSC_JOURNAL_BYTES);return 0;
}
static int fake_load(void *d,uint8_t out[PSC_JOURNAL_BYTES]) {return load(d,out);}
static int fake_commit(void *ctx,const uint8_t in[PSC_JOURNAL_BYTES]) {
    fake_disk *d=ctx; ++d->commits;
    if(d->failure==1) return -1; /* interrupted before durable replacement */
    memcpy(d->bytes,in,PSC_JOURNAL_BYTES);d->present=1;
    if(d->failure==2) return -1; /* ambiguous: replacement visible, commit not acknowledged */
    if(d->failure==3) d->bytes[17]^=1; /* verify detects corrupt write/readback */
    if(d->failure==4) d->bad_load=1;
    return 0;
}
static int fake_archive(void *ctx,uint64_t rev) {
    fake_disk *d=ctx; (void)rev;
    if(d->archive_failure || d->archived || !d->present) return -1;
    memcpy(d->old,d->bytes,PSC_JOURNAL_BYTES); d->archived=1; return 0;
}
static psc_j_store store(fake_disk *d) {return (psc_j_store){d,fake_load,fake_commit,fake_archive};}
static psc_schedule s={100000,7200,960,20};
static psc_observation observation(uint64_t t) {return (psc_observation){t,UINT64_MAX,1,80,0};}
int main(void) {
    fake_disk disk={0}; psc_journal j={0}, reboot={0}; psc_result r;
    CHECK(psc_journal_open(&j,store(&disk),7,s)==PSC_J_ABSENT);
    CHECK(psc_journal_begin(&j,observation(100000),&r)==PSC_J_INVALID);
    CHECK(psc_journal_provision(&j,store(&disk),7,s,100000)==PSC_J_OK);
    CHECK(psc_journal_provision(&reboot,store(&disk),7,s,100000)==PSC_J_EXISTS);
    CHECK(psc_journal_open(&reboot,store(&disk),8,s)==PSC_J_MISMATCH);
    psc_schedule changed=s;changed.min_battery_pct=25;
    CHECK(psc_journal_open(&reboot,store(&disk),7,changed)==PSC_J_MISMATCH);
    psc_j_record decoded;
    CHECK(psc_journal_decode(disk.bytes,&decoded)==PSC_J_OK);
    CHECK(decoded.generation==1 && decoded.state==PSC_J_EMPTY);
    /* Every one-bit corruption in the serialized record is rejected. */
    for(unsigned i=0;i<PSC_JOURNAL_BYTES;i++) for(unsigned b=0;b<8;b++) {
        uint8_t bad[PSC_JOURNAL_BYTES];memcpy(bad,disk.bytes,sizeof(bad));bad[i]^=(uint8_t)(1u<<b);
        CHECK(psc_journal_decode(bad,&decoded)==PSC_J_CORRUPT);
    }
    psc_observation o=observation(100000);
    o.busy=1;CHECK(psc_journal_begin(&j,o,&r)==PSC_J_OK && r.decision==PSC_BUSY);
    o.busy=0;o.battery_pct=19;CHECK(psc_journal_begin(&j,o,&r)==PSC_J_OK && r.decision==PSC_LOW_BATTERY);
    o.battery_pct=-1;CHECK(psc_journal_begin(&j,o,&r)==PSC_J_OK && r.decision==PSC_BATTERY_UNKNOWN);
    o.battery_pct=80;o.clock_valid=0;CHECK(psc_journal_begin(&j,o,&r)==PSC_J_OK && r.decision==PSC_CLOCK_UNKNOWN);
    o.clock_valid=1;CHECK(psc_journal_begin(&j,o,&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(j.record.state==PSC_J_RESERVED && j.record.due_s==100000);
    CHECK(psc_journal_recover(&j)==PSC_J_BUSY);
    CHECK(psc_journal_begin(&j,observation(107200),&r)==PSC_J_BUSY && r.decision==PSC_INVALID);
    CHECK(psc_journal_finish(&j,99999,PSC_J_COMPLETED)==PSC_J_INVALID);
    CHECK(psc_journal_finish(&j,100000,PSC_J_EMPTY)==PSC_J_INVALID);
    CHECK(psc_journal_open(&reboot,store(&disk),7,s)==PSC_J_OK);
    CHECK(reboot.record.state==PSC_J_RESERVED);
    CHECK(psc_journal_finish(&reboot,100000,PSC_J_COMPLETED)==PSC_J_INVALID);
    CHECK(psc_journal_begin(&reboot,observation(107200),&r)==PSC_J_BUSY);
    CHECK(psc_journal_recover(&reboot)==PSC_J_OK);
    CHECK(reboot.record.state==PSC_J_INTERRUPTED);
    CHECK(psc_journal_begin(&reboot,observation(100010),&r)==PSC_J_OK && r.decision==PSC_WAIT);
    CHECK(psc_journal_begin(&reboot,observation(107200),&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(psc_journal_finish(&reboot,107200,PSC_J_COMPLETED)==PSC_J_OK);
    CHECK(psc_journal_open(&j,store(&disk),7,s)==PSC_J_OK && j.record.state==PSC_J_COMPLETED);
    CHECK(psc_journal_begin(&j,observation(100001),&r)==PSC_J_OK && r.decision==PSC_WAIT);
    CHECK(psc_journal_begin(&j,observation(114400+961),&r)==PSC_J_OK && r.decision==PSC_EXPIRED);
    CHECK(psc_journal_begin(&j,observation(121600),&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(psc_journal_finish(&j,121600,PSC_J_FAILED)==PSC_J_OK);

    for(int fail=1;fail<=4;fail++) {
        fake_disk d={0}; psc_journal a,b;
        CHECK(psc_journal_provision(&a,store(&d),7,s,100000)==PSC_J_OK);
        d.failure=fail;
        CHECK(psc_journal_begin(&a,observation(100000),&r)==PSC_J_IO && r.decision==PSC_INVALID);
        CHECK(!a.usable);
        CHECK(psc_journal_begin(&a,observation(107200),&r)==PSC_J_INVALID);
        d.failure=0;d.bad_load=0;
        psc_j_rc rc=psc_journal_open(&b,store(&d),7,s);
        if(fail==3) {CHECK(rc==PSC_J_CORRUPT);CHECK(psc_journal_provision(&a,store(&d),7,s,100000)==PSC_J_EXISTS);continue;}
        CHECK(rc==PSC_J_OK);
        if(fail==1) CHECK(psc_journal_begin(&b,observation(100000),&r)==PSC_J_OK && r.decision==PSC_READY);
        else {
            CHECK(b.record.state==PSC_J_RESERVED);
            CHECK(psc_journal_recover(&b)==PSC_J_OK);
            CHECK(psc_journal_begin(&b,observation(100000),&r)==PSC_J_OK && r.decision==PSC_WAIT);
        }
    }
    /* Outcome write failure leaves the prior durable reservation, which must not
     * become a success or run again after a restart. */
    fake_disk f={0};CHECK(psc_journal_provision(&j,store(&f),7,s,100000)==PSC_J_OK);
    CHECK(psc_journal_begin(&j,observation(100000),&r)==PSC_J_OK && r.decision==PSC_READY);
    f.failure=1;CHECK(psc_journal_finish(&j,100000,PSC_J_COMPLETED)==PSC_J_IO);
    f.failure=0;CHECK(psc_journal_open(&reboot,store(&f),7,s)==PSC_J_OK);
    CHECK(psc_journal_recover(&reboot)==PSC_J_OK && reboot.record.state==PSC_J_INTERRUPTED);
    CHECK(psc_journal_begin(&reboot,observation(100000),&r)==PSC_J_OK && r.decision==PSC_WAIT);

    /* Explicit migration preserves the absolute consumed time even for a
     * shifted phase and changed interval: no slot ordinal is reinterpreted. */
    fake_disk migration={0};psc_schedule newer={100005,3600,900,20};
    CHECK(psc_journal_provision(&j,store(&migration),7,s,100000)==PSC_J_OK);
    CHECK(psc_journal_begin(&j,observation(100000),&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(psc_journal_migrate(&j,8,newer,100010)==PSC_J_BUSY);
    CHECK(psc_journal_finish(&j,100000,PSC_J_COMPLETED)==PSC_J_OK);
    CHECK(psc_journal_migrate(&j,7,newer,100010)==PSC_J_INVALID);
    CHECK(psc_journal_migrate(&j,6,newer,100010)==PSC_J_INVALID);
    CHECK(psc_journal_migrate(&j,8,newer,90000)==PSC_J_INVALID);
    CHECK(psc_journal_migrate(&j,8,newer,100010)==PSC_J_OK);
    CHECK(j.record.state==PSC_J_WATERMARK && j.record.due_s==100010);
    CHECK(psc_journal_open(&reboot,store(&migration),7,s)==PSC_J_MISMATCH);
    CHECK(psc_journal_open(&reboot,store(&migration),8,newer)==PSC_J_OK);
    CHECK(psc_journal_begin(&reboot,observation(100015),&r)==PSC_J_OK && r.decision==PSC_WAIT);
    CHECK(psc_journal_begin(&reboot,observation(103605),&r)==PSC_J_OK && r.decision==PSC_READY && r.due_s==103605);
    CHECK(psc_journal_finish(&reboot,103605,PSC_J_COMPLETED)==PSC_J_OK);
    /* Poison an ambiguous migration write: no permission until reopen. */
    migration.failure=2;
    CHECK(psc_journal_migrate(&reboot,9,s,103610)==PSC_J_IO && !reboot.usable);
    migration.failure=0;
    CHECK(psc_journal_open(&j,store(&migration),9,s)==PSC_J_OK);
    CHECK(j.record.state==PSC_J_WATERMARK && j.record.due_s==103610);

    /* Even an empty old schedule must not replay due times earlier than
     * the explicit revision change time. */
    fake_disk empty={0};
    CHECK(psc_journal_provision(&j,store(&empty),7,s,100000)==PSC_J_OK);
    CHECK(psc_journal_migrate(&j,8,newer,100010)==PSC_J_OK);
    CHECK(j.record.state==PSC_J_WATERMARK && j.record.due_s==100010);
    CHECK(psc_journal_begin(&j,observation(100019),&r)==PSC_J_OK && r.decision==PSC_WAIT);

    /* Rejected future-clock sample must not persist/consume any slot.
     * Reproduce the original 40000-interval jump and return. */
    fake_disk clock_disk={0};
    CHECK(psc_journal_provision(&j,store(&clock_disk),7,s,100000)==PSC_J_OK);
    CHECK(psc_journal_begin(&j,observation(90000),&r)==PSC_J_OK && r.decision==PSC_CLOCK_BACKWARD);
    CHECK(j.record.state==PSC_J_EMPTY);
    CHECK(psc_journal_begin(&j,observation(100000),&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(psc_journal_confirm_clock(&j,100000)==PSC_J_BUSY);
    CHECK(psc_journal_finish(&j,100000,PSC_J_COMPLETED)==PSC_J_OK);
    unsigned writes=clock_disk.commits;
    uint64_t wrong=100000+7200*UINT64_C(40000);
    CHECK(psc_journal_begin(&j,observation(wrong),&r)==PSC_J_OK && r.decision==PSC_CLOCK_FORWARD);
    CHECK(clock_disk.commits==writes && j.record.due_s==100000);
    CHECK(psc_journal_begin(&j,observation(107200),&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(psc_journal_finish(&j,107200,PSC_J_COMPLETED)==PSC_J_OK);
    /* Genuine long shutdown: explicit independent UTC verification required,
     * no replay of missed slots, and subsequent large backward jump distinct. */
    uint64_t long_sleep=107200+7200*UINT64_C(90);
    CHECK(psc_journal_begin(&j,observation(long_sleep),&r)==PSC_J_OK && r.decision==PSC_CLOCK_FORWARD);
    CHECK(psc_journal_confirm_clock(&j,long_sleep)==PSC_J_OK);
    CHECK(psc_journal_open(&reboot,store(&clock_disk),7,s)==PSC_J_OK);
    CHECK(reboot.record.clock_anchor_s==long_sleep);
    CHECK(psc_journal_begin(&reboot,observation(long_sleep),&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(psc_journal_finish(&reboot,long_sleep,PSC_J_COMPLETED)==PSC_J_OK);
    CHECK(psc_journal_begin(&reboot,observation(107200),&r)==PSC_J_OK && r.decision==PSC_CLOCK_BACKWARD);
    CHECK(psc_journal_confirm_clock(&reboot,107200)==PSC_J_INVALID);

    /* Reset deliberately uses a verified current time as cutoff, does not
     * pretend to know lost history and cannot reset an intact record. */
    fake_disk corrupt={0};
    CHECK(psc_journal_reset_corrupt(&j,store(&corrupt),70,s,100000)==PSC_J_ABSENT);
    CHECK(psc_journal_provision(&j,store(&corrupt),7,s,100000)==PSC_J_OK);
    CHECK(psc_journal_reset_corrupt(&reboot,store(&corrupt),70,s,100000)==PSC_J_EXISTS);
    CHECK(!corrupt.archived);
    corrupt.bytes[0]^=1; uint8_t original[PSC_JOURNAL_BYTES];
    memcpy(original,corrupt.bytes,sizeof(original));
    corrupt.archive_failure=1;
    CHECK(psc_journal_reset_corrupt(&reboot,store(&corrupt),70,s,100001)==PSC_J_IO);
    CHECK(!corrupt.archived && !reboot.usable && memcmp(original,corrupt.bytes,sizeof(original))==0);
    corrupt.archive_failure=0;
    CHECK(psc_journal_reset_corrupt(&reboot,store(&corrupt),70,s,100001)==PSC_J_OK);
    CHECK(corrupt.archived && memcmp(original,corrupt.old,sizeof(original))==0);
    CHECK(reboot.record.state==PSC_J_WATERMARK && reboot.record.due_s==100001);
    CHECK(psc_journal_begin(&reboot,observation(100002),&r)==PSC_J_OK && r.decision==PSC_WAIT);
    CHECK(psc_journal_begin(&reboot,observation(107200),&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(psc_journal_finish(&reboot,107200,PSC_J_COMPLETED)==PSC_J_OK);

    /* An archive survives ambiguous replacement and prevents unacknowledged
     * side effects until a successful fresh open reveals the new state. */
    fake_disk ambiguous={0};
    CHECK(psc_journal_provision(&j,store(&ambiguous),7,s,100000)==PSC_J_OK);
    ambiguous.bytes[0]^=1; memcpy(original,ambiguous.bytes,sizeof(original));
    ambiguous.failure=2;
    CHECK(psc_journal_reset_corrupt(&reboot,store(&ambiguous),72,s,100001)==PSC_J_IO);
    CHECK(!reboot.usable && ambiguous.archived && memcmp(original,ambiguous.old,sizeof(original))==0);
    ambiguous.failure=0;
    CHECK(psc_journal_open(&reboot,store(&ambiguous),72,s)==PSC_J_OK);
    CHECK(psc_journal_begin(&reboot,observation(100002),&r)==PSC_J_OK && r.decision==PSC_WAIT);

    /* Revision audit: trusted wakes must advance the anchor even with no
     * accepted slots. The preferred 3 h / 30 min configuration must recover
     * automatically after prolonged low battery, while coalescing writes. */
    const psc_schedule three_hours={100000,10800,1800,20};
    fake_disk low={0};
    CHECK(psc_journal_provision(&j,store(&low),7,three_hours,100000)==PSC_J_OK);
    for(unsigned i=1;i<=100;i++) {
        psc_observation t=observation(100000+i*UINT64_C(900));t.battery_pct=0;
        CHECK(psc_journal_begin(&j,t,&r)==PSC_J_OK);
        CHECK(r.decision==PSC_LOW_BATTERY || r.decision==PSC_EXPIRED);
        CHECK(j.record.state==PSC_J_EMPTY && j.record.due_s==0);
        /* Untrusted or backward samples cannot advance clock metadata. */
        const uint64_t anchor=j.record.clock_anchor_s;
        t.clock_valid=0;t.now_s+=UINT64_C(1000000000);
        CHECK(psc_journal_begin(&j,t,&r)==PSC_J_OK && r.decision==PSC_CLOCK_UNKNOWN);
        CHECK(j.record.clock_anchor_s==anchor);
        CHECK(psc_journal_open_current(&j,store(&low))==PSC_J_OK);
    }
    CHECK(low.commits==5); /* provision + four six-hour checkpoints, no reservation */
    CHECK(j.record.clock_anchor_s==186400);
    CHECK(psc_journal_begin(&j,observation(197200),&r)==PSC_J_OK &&
          r.decision==PSC_READY && r.due_s==197200);
    CHECK(psc_journal_finish(&j,r.due_s,PSC_J_COMPLETED)==PSC_J_OK);
    /* Uncertain checkpoint writes are fail-closed, and never consume a slot. */
    for(int fail=1;fail<=4;fail++) {
        fake_disk chk={0};CHECK(psc_journal_provision(&j,store(&chk),7,three_hours,100000)==PSC_J_OK);
        chk.failure=fail;psc_observation t=observation(121600);t.battery_pct=0;
        CHECK(psc_journal_begin(&j,t,&r)==PSC_J_IO && r.decision==PSC_INVALID && !j.usable);
        chk.failure=0;chk.bad_load=0;
        if(fail==3) {CHECK(psc_journal_open_current(&reboot,store(&chk))==PSC_J_CORRUPT);continue;}
        CHECK(psc_journal_open_current(&reboot,store(&chk))==PSC_J_OK);
        CHECK(reboot.record.due_s==0 && reboot.record.state==PSC_J_EMPTY);
        CHECK(reboot.record.clock_anchor_s==(fail==1?100000u:121600u));
    }
    /* A daily schedule tolerates a 24h gap with ±30 s jitter, including an
     * early wake before the due time. A 48h interval must not be rejected
     * by a fixed 24h threshold. */
    psc_schedule daily={100000,86400,1800,20};
    fake_disk day={0};CHECK(psc_journal_provision(&j,store(&day),7,daily,100000)==PSC_J_OK);
    for(unsigned i=0;i<8;i++){
        uint64_t due=daily.first_due_s+i*(uint64_t)daily.interval_s;
        if(i==3) {
            CHECK(psc_journal_begin(&j,observation(due-30),&r)==PSC_J_OK &&
                  r.decision==PSC_WAIT);
        }
        uint64_t now=due+(i%2?30u:0u);
        CHECK(psc_journal_begin(&j,observation(now),&r)==PSC_J_OK &&
              r.decision==PSC_READY && r.due_s==due);
        CHECK(psc_journal_finish(&j,due,PSC_J_COMPLETED)==PSC_J_OK);
        CHECK(psc_journal_open_current(&j,store(&day))==PSC_J_OK);
    }
    psc_schedule two_days={100000,172800,1800,20};
    fake_disk twice={0};CHECK(psc_journal_provision(&j,store(&twice),7,two_days,100000)==PSC_J_OK);
    CHECK(psc_journal_begin(&j,observation(100000),&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(psc_journal_finish(&j,100000,PSC_J_COMPLETED)==PSC_J_OK);
    CHECK(psc_journal_open_current(&j,store(&twice))==PSC_J_OK);
    CHECK(psc_journal_begin(&j,observation(272830),&r)==PSC_J_OK &&
          r.decision==PSC_READY && r.due_s==272800);
    CHECK(psc_journal_finish(&j,r.due_s,PSC_J_COMPLETED)==PSC_J_OK);
    /* Widen before arithmetic: max uint32_t interval and grace, valid due. */
    psc_schedule giant={1000,UINT32_MAX,UINT32_MAX-1,20};
    fake_disk wide={0};CHECK(psc_journal_provision(&j,store(&wide),7,giant,1000)==PSC_J_OK);
    uint64_t big_due=UINT64_C(1000)+UINT32_MAX;
    CHECK(psc_journal_begin(&j,observation(big_due),&r)==PSC_J_OK &&
          r.decision==PSC_READY && r.due_s==big_due);
    CHECK(psc_journal_finish(&j,big_due,PSC_J_COMPLETED)==PSC_J_OK);
    /* Long power-off: caller obtains independent verified UTC, reanchors,
     * refreshes battery/busy and then retries. Suspect time alone never grants. */
    fake_disk outage={0};CHECK(psc_journal_provision(&j,store(&outage),7,three_hours,100000)==PSC_J_OK);
    CHECK(psc_journal_begin(&j,observation(197200),&r)==PSC_J_OK && r.decision==PSC_CLOCK_FORWARD);
    CHECK(j.record.state==PSC_J_EMPTY && outage.commits==1);
    /* Independently verified UTC is 15 s later than the rejected RTC sample. */
    CHECK(psc_journal_confirm_clock(&j,197215)==PSC_J_OK);
    CHECK(psc_journal_open_current(&j,store(&outage))==PSC_J_OK);
    psc_observation fresh=observation(197215);fresh.busy=1;
    CHECK(psc_journal_begin(&j,fresh,&r)==PSC_J_OK && r.decision==PSC_BUSY);
    fresh.busy=0;
    CHECK(psc_journal_begin(&j,fresh,&r)==PSC_J_OK && r.decision==PSC_READY && r.due_s==197200);
    CHECK(psc_journal_finish(&j,r.due_s,PSC_J_COMPLETED)==PSC_J_OK);
    /* Atomic schedule ownership eliminates a second config-file commit.
     * Each possible store boundary reopens exactly the prior or new full
     * revision+schedule+watermark, never a mixture. Corruption fails closed.
     * Explicit open(expected) keeps the original strict mismatch rule. */
    const psc_schedule altered={100005,10800,1800,35};
    for(int fail=0;fail<=4;fail++) {
        fake_disk tx={0};CHECK(psc_journal_provision(&j,store(&tx),7,s,100000)==PSC_J_OK);
        CHECK(psc_journal_begin(&j,observation(100000),&r)==PSC_J_OK && r.decision==PSC_READY);
        CHECK(psc_journal_finish(&j,100000,PSC_J_COMPLETED)==PSC_J_OK);
        tx.failure=fail;
        psc_j_rc rc=psc_journal_migrate(&j,8,altered,100010);
        CHECK(rc==(fail?PSC_J_IO:PSC_J_OK));
        if(fail) {
            CHECK(!j.usable);
            CHECK(psc_journal_begin(&j,observation(100010),&r)==PSC_J_INVALID);
        }
        /* Simulated power loss: reset handle and restore store availability.
         * fail1 before replace, fail2 after replacement but unknown commit,
         * fail3 corrupt replacement, fail4 durable replacement/readback fails. */
        tx.failure=0;tx.bad_load=0;
        if(fail==3) {
            CHECK(psc_journal_open_current(&reboot,store(&tx))==PSC_J_CORRUPT);
            CHECK(!reboot.usable);
            CHECK(psc_journal_provision(&reboot,store(&tx),8,altered,100010)==PSC_J_EXISTS);
            continue;
        }
        CHECK(psc_journal_open_current(&reboot,store(&tx))==PSC_J_OK);
        const int old=(fail==1);
        CHECK(reboot.record.revision==(old?7u:8u));
        CHECK(reboot.record.schedule.first_due_s==(old?s.first_due_s:altered.first_due_s));
        CHECK(reboot.record.schedule.interval_s==(old?s.interval_s:altered.interval_s));
        CHECK(reboot.record.schedule.grace_s==(old?s.grace_s:altered.grace_s));
        CHECK(reboot.record.schedule.min_battery_pct==(old?s.min_battery_pct:altered.min_battery_pct));
        CHECK(reboot.record.due_s==(old?100000u:100010u));
        CHECK(psc_journal_open(&j,store(&tx),old?8:7,old?altered:s)==PSC_J_MISMATCH);
        CHECK(!j.usable);
        /* Both possible durable states refuse another patrol at migration. */
        CHECK(psc_journal_begin(&reboot,observation(100015),&r)==PSC_J_OK && r.decision==PSC_WAIT);
        uint64_t next=old?107200:110805;
        CHECK(psc_journal_begin(&reboot,observation(next),&r)==PSC_J_OK &&
              r.decision==PSC_READY && r.due_s==next);
        CHECK(psc_journal_finish(&reboot,next,PSC_J_COMPLETED)==PSC_J_OK);
    }
    CHECK(psc_journal_open_current(NULL,store(&low))==PSC_J_INVALID);

    /* Deterministic stress traces: many reboot, power-loss, busy, and
     * clock/battery cases, with action IDs checked before each side effect. */
    uint32_t rng=0x5c261225u;unsigned actions=0;
    for(unsigned trace=0;trace<200;trace++){
        fake_disk d={0};psc_journal a;CHECK(psc_journal_provision(&a,store(&d),7,s,100000)==PSC_J_OK);
        uint64_t now=s.first_due_s,last_action=0;
        for(unsigned step=0;step<100;step++){
            rng=rng*1664525u+1013904223u;
            now+=300+rng%900;
            if(rng%9==0 && now>s.first_due_s+250) now-=250;
            psc_observation t=observation(now);
            t.clock_valid=(rng%29)!=0;t.battery_pct=(int)(rng%110)-5;t.busy=rng%7==0;
            d.failure=rng%13==0?1:(rng%17==0?2:0);
            psc_j_rc rc=psc_journal_begin(&a,t,&r);
            if(rc==PSC_J_OK && r.decision==PSC_READY){
                CHECK(r.due_s>last_action && r.due_s<=now);
                CHECK(t.clock_valid && t.battery_pct>=20 && t.battery_pct<=100 && !t.busy);
                last_action=r.due_s;actions++;
                if(rng%5!=0){
                    d.failure=rng%11==0?1:(rng%19==0?2:0);
                    rc=psc_journal_finish(&a,r.due_s,rng%4?PSC_J_COMPLETED:PSC_J_FAILED);
                    CHECK(rc==PSC_J_OK || rc==PSC_J_IO);
                }
            }else CHECK(rc==PSC_J_OK || (rc==PSC_J_IO && r.decision==PSC_INVALID));
            d.failure=0;
            /* Simulated power loss: always reconstruct from the committed bytes. */
            CHECK(psc_journal_open(&a,store(&d),7,s)==PSC_J_OK);
            CHECK(psc_journal_recover(&a)==PSC_J_OK);
            CHECK(a.record.state!=PSC_J_RESERVED);
            CHECK(a.record.due_s>=last_action);
        }
    }
    printf("journal: 20,000 simulated wake/reboot steps; %u unique granted slots\n",actions);

    /* POSIX adapter: use an isolated directory and real fsync + rename. */
    char dir[]="/tmp/psc-journal-test-XXXXXX";CHECK(mkdtemp(dir)!=NULL);
    int fd=open(dir,O_RDONLY|O_DIRECTORY);CHECK(fd>=0);
    psc_j_posix p={fd};psc_j_store ps=psc_j_posix_store(&p);
    CHECK(psc_journal_open(&j,ps,77,s)==PSC_J_ABSENT);
    CHECK(psc_journal_provision(&j,ps,77,s,100000)==PSC_J_OK);
    CHECK(psc_journal_begin(&j,observation(100000),&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(close(fd)==0);
    fd=open(dir,O_RDONLY|O_DIRECTORY);CHECK(fd>=0);p.dirfd=fd;
    CHECK(psc_journal_open(&reboot,ps,77,s)==PSC_J_OK && reboot.record.state==PSC_J_RESERVED);
    CHECK(psc_journal_recover(&reboot)==PSC_J_OK);
    CHECK(psc_journal_begin(&reboot,observation(100000),&r)==PSC_J_OK && r.decision==PSC_WAIT);
    CHECK(psc_journal_begin(&reboot,observation(107200),&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(psc_journal_finish(&reboot,107200,PSC_J_COMPLETED)==PSC_J_OK);
    CHECK(psc_journal_open(&j,ps,77,s)==PSC_J_OK && j.record.state==PSC_J_COMPLETED);
    /* Real POSIX adapter: revision and schedule are recovered from the
     * same durable replacement as the migrated consumption cutoff. */
    CHECK(psc_journal_migrate(&j,78,altered,108000)==PSC_J_OK);
    CHECK(close(fd)==0);
    fd=open(dir,O_RDONLY|O_DIRECTORY);CHECK(fd>=0);p.dirfd=fd;
    CHECK(psc_journal_open_current(&reboot,ps)==PSC_J_OK);
    CHECK(reboot.record.revision==78 && reboot.record.schedule.first_due_s==altered.first_due_s);
    CHECK(reboot.record.schedule.interval_s==altered.interval_s &&
          reboot.record.schedule.grace_s==altered.grace_s &&
          reboot.record.schedule.min_battery_pct==altered.min_battery_pct);
    CHECK(reboot.record.due_s==108000 && reboot.record.state==PSC_J_WATERMARK);
    CHECK(psc_journal_open(&j,ps,77,s)==PSC_J_MISMATCH && !j.usable);
    CHECK(psc_journal_begin(&reboot,observation(108001),&r)==PSC_J_OK &&
          (r.decision==PSC_WAIT || r.decision==PSC_EXPIRED));
    int file=openat(fd,"patrol.journal",O_WRONLY|O_TRUNC);CHECK(file>=0);
    CHECK(write(file,"bad",3)==3);CHECK(close(file)==0);
    CHECK(psc_journal_open(&j,ps,77,s)==PSC_J_CORRUPT);
    CHECK(psc_journal_provision(&j,ps,77,s,100000)==PSC_J_EXISTS);
    CHECK(psc_journal_reset_corrupt(&j,ps,79,s,108000)==PSC_J_OK);
    CHECK(j.record.state==PSC_J_WATERMARK && j.record.due_s==108000);
    file=openat(fd,"patrol.journal.corrupt.79",O_RDONLY);CHECK(file>=0);
    char backup[4]={0};CHECK(read(file,backup,sizeof(backup))==3 && strcmp(backup,"bad")==0);
    CHECK(close(file)==0);
    CHECK(psc_journal_open(&reboot,ps,79,s)==PSC_J_OK && reboot.record.due_s==108000);
    CHECK(psc_journal_begin(&reboot,observation(108001),&r)==PSC_J_OK && r.decision==PSC_WAIT);
    /* Archive name collision refuses reset and preserves previous archives. */
    file=openat(fd,"patrol.journal",O_WRONLY|O_TRUNC);CHECK(file>=0);
    CHECK(write(file,"bad2",4)==4);CHECK(close(file)==0);
    CHECK(psc_journal_reset_corrupt(&j,ps,79,s,108000)==PSC_J_IO);
    CHECK(psc_journal_open(&reboot,ps,79,s)==PSC_J_CORRUPT);
    file=openat(fd,"patrol.journal.corrupt.79",O_RDONLY);CHECK(file>=0);
    memset(backup,0,sizeof(backup));CHECK(read(file,backup,sizeof(backup))==3 && strcmp(backup,"bad")==0);
    CHECK(close(file)==0);
    /* Remove only files created by this run in its private directory. */
    CHECK(unlinkat(fd,"patrol.journal.corrupt.79",0)==0);
    CHECK(unlinkat(fd,"patrol.journal",0)==0);CHECK(close(fd)==0);CHECK(rmdir(dir)==0);

    printf("journal: %u checks, including 544 single-bit corruption tests and real POSIX persistence\n",checks);
    return 0;
}
