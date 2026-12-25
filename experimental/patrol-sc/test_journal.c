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
static psc_j_store store(fake_disk *d) {return (psc_j_store){d,fake_load,fake_commit};}
static psc_schedule s={100000,7200,960,20};
static psc_observation observation(uint64_t t) {return (psc_observation){t,UINT64_MAX,1,80,0};}
int main(void) {
    fake_disk disk={0}; psc_journal j={0}, reboot={0}; psc_result r;
    CHECK(psc_journal_open(&j,store(&disk),7,s)==PSC_J_ABSENT);
    CHECK(psc_journal_begin(&j,observation(100000),&r)==PSC_J_INVALID);
    CHECK(psc_journal_provision(&j,store(&disk),7,s)==PSC_J_OK);
    CHECK(psc_journal_provision(&reboot,store(&disk),7,s)==PSC_J_EXISTS);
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
        CHECK(psc_journal_provision(&a,store(&d),7,s)==PSC_J_OK);
        d.failure=fail;
        CHECK(psc_journal_begin(&a,observation(100000),&r)==PSC_J_IO && r.decision==PSC_INVALID);
        CHECK(!a.usable);
        CHECK(psc_journal_begin(&a,observation(107200),&r)==PSC_J_INVALID);
        d.failure=0;d.bad_load=0;
        psc_j_rc rc=psc_journal_open(&b,store(&d),7,s);
        if(fail==3) {CHECK(rc==PSC_J_CORRUPT);CHECK(psc_journal_provision(&a,store(&d),7,s)==PSC_J_EXISTS);continue;}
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
    fake_disk f={0};CHECK(psc_journal_provision(&j,store(&f),7,s)==PSC_J_OK);
    CHECK(psc_journal_begin(&j,observation(100000),&r)==PSC_J_OK && r.decision==PSC_READY);
    f.failure=1;CHECK(psc_journal_finish(&j,100000,PSC_J_COMPLETED)==PSC_J_IO);
    f.failure=0;CHECK(psc_journal_open(&reboot,store(&f),7,s)==PSC_J_OK);
    CHECK(psc_journal_recover(&reboot)==PSC_J_OK && reboot.record.state==PSC_J_INTERRUPTED);
    CHECK(psc_journal_begin(&reboot,observation(100000),&r)==PSC_J_OK && r.decision==PSC_WAIT);

    /* Deterministic stress traces: many reboot, power-loss, busy, and
     * clock/battery cases, with action IDs checked before each side effect. */
    uint32_t rng=0x5c261225u;unsigned actions=0;
    for(unsigned trace=0;trace<200;trace++){
        fake_disk d={0};psc_journal a;CHECK(psc_journal_provision(&a,store(&d),7,s)==PSC_J_OK);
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
    CHECK(psc_journal_provision(&j,ps,77,s)==PSC_J_OK);
    CHECK(psc_journal_begin(&j,observation(100000),&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(close(fd)==0);
    fd=open(dir,O_RDONLY|O_DIRECTORY);CHECK(fd>=0);p.dirfd=fd;
    CHECK(psc_journal_open(&reboot,ps,77,s)==PSC_J_OK && reboot.record.state==PSC_J_RESERVED);
    CHECK(psc_journal_recover(&reboot)==PSC_J_OK);
    CHECK(psc_journal_begin(&reboot,observation(100000),&r)==PSC_J_OK && r.decision==PSC_WAIT);
    CHECK(psc_journal_begin(&reboot,observation(107200),&r)==PSC_J_OK && r.decision==PSC_READY);
    CHECK(psc_journal_finish(&reboot,107200,PSC_J_COMPLETED)==PSC_J_OK);
    CHECK(psc_journal_open(&j,ps,77,s)==PSC_J_OK && j.record.state==PSC_J_COMPLETED);
    int file=openat(fd,"patrol.journal",O_WRONLY|O_TRUNC);CHECK(file>=0);
    CHECK(write(file,"bad",3)==3);CHECK(close(file)==0);
    CHECK(psc_journal_open(&j,ps,77,s)==PSC_J_CORRUPT);
    CHECK(psc_journal_provision(&j,ps,77,s)==PSC_J_EXISTS);
    /* Remove only files created by this run in its private directory. */
    CHECK(unlinkat(fd,"patrol.journal",0)==0);CHECK(close(fd)==0);CHECK(rmdir(dir)==0);

    printf("journal: %u checks, including 480 single-bit corruption tests and real POSIX persistence\n",checks);
    return 0;
}
