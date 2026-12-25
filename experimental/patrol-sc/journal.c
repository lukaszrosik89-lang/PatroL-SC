/* SPDX-License-Identifier: MIT */
#include "journal.h"
#include <string.h>

static void put32(uint8_t *p, uint32_t v) {
    for(unsigned i=0;i<4;i++) p[i]=(uint8_t)(v>>(8*i));
}
static uint32_t get32(const uint8_t *p) {
    uint32_t v=0; for(unsigned i=0;i<4;i++) v|=(uint32_t)p[i]<<(8*i); return v;
}
static void put64(uint8_t *p, uint64_t v) {
    for(unsigned i=0;i<8;i++) p[i]=(uint8_t)(v>>(8*i));
}
static uint64_t get64(const uint8_t *p) {
    uint64_t v=0; for(unsigned i=0;i<8;i++) v|=(uint64_t)p[i]<<(8*i); return v;
}
static uint32_t crc32(const uint8_t *p,size_t n) {
    uint32_t c=UINT32_MAX;
    for(size_t i=0;i<n;i++) {
        c^=p[i];
        for(unsigned j=0;j<8;j++) c=(c>>1)^((c&1u)?UINT32_C(0xedb88320):0);
    }
    return ~c;
}
static int valid_schedule(psc_schedule s) {
    return s.first_due_s!=0 && s.interval_s!=0 &&
        s.grace_s<s.interval_s && s.min_battery_pct<=100;
}
static int same_schedule(psc_schedule a,psc_schedule b) {
    return a.first_due_s==b.first_due_s && a.interval_s==b.interval_s &&
        a.grace_s==b.grace_s && a.min_battery_pct==b.min_battery_pct;
}
static int valid_record(const psc_j_record *r) {
    if(!r || !r->revision || !r->generation || !valid_schedule(r->schedule) ||
        r->state<PSC_J_EMPTY || r->state>PSC_J_WATERMARK || !r->clock_anchor_s) return 0;
    if(r->state==PSC_J_EMPTY) return r->due_s==0 && r->generation%2==1;
    if(r->state==PSC_J_WATERMARK) return r->due_s!=0 && r->generation%2==1;
    return r->generation>=2 &&
        (r->state==PSC_J_RESERVED ? r->generation%2==0 : r->generation>=3 && r->generation%2==1) &&
        r->due_s>=r->schedule.first_due_s &&
        (r->due_s-r->schedule.first_due_s)%r->schedule.interval_s==0;
}
psc_j_rc psc_journal_encode(const psc_j_record *r,uint8_t out[PSC_JOURNAL_BYTES]) {
    if(!out || !valid_record(r)) return PSC_J_INVALID;
    memset(out,0,PSC_JOURNAL_BYTES);
    memcpy(out,"PSCJ",4); out[4]=2; out[5]=(uint8_t)r->state;
    put64(out+8,r->revision); put64(out+16,r->schedule.first_due_s);
    put32(out+24,r->schedule.interval_s); put32(out+28,r->schedule.grace_s);
    out[32]=r->schedule.min_battery_pct; put64(out+40,r->generation);
    put64(out+48,r->due_s); put64(out+56,r->clock_anchor_s);
    put32(out+64,crc32(out,64)); return PSC_J_OK;
}
psc_j_rc psc_journal_decode(const uint8_t in[PSC_JOURNAL_BYTES],psc_j_record *r) {
    if(!in || !r) return PSC_J_INVALID;
    if(memcmp(in,"PSCJ",4)!=0 || in[4]!=2 || in[6] || in[7] ||
        in[5]>PSC_J_WATERMARK || get32(in+64)!=crc32(in,64)) return PSC_J_CORRUPT;
    for(unsigned i=33;i<40;i++) if(in[i]) return PSC_J_CORRUPT;
    psc_j_record v={0};
    v.state=(psc_j_state)in[5]; v.revision=get64(in+8);
    v.schedule.first_due_s=get64(in+16); v.schedule.interval_s=get32(in+24);
    v.schedule.grace_s=get32(in+28); v.schedule.min_battery_pct=in[32];
    v.generation=get64(in+40); v.due_s=get64(in+48);
    v.clock_anchor_s=get64(in+56);
    if(!valid_record(&v)) return PSC_J_CORRUPT;
    *r=v; return PSC_J_OK;
}
static psc_j_rc store_record(psc_journal *j,const psc_j_record *r) {
    uint8_t data[PSC_JOURNAL_BYTES], check[PSC_JOURNAL_BYTES];
    if(psc_journal_encode(r,data)!=PSC_J_OK) return PSC_J_INVALID;
    if(j->store.commit(j->store.ctx,data)!=0 ||
        j->store.load(j->store.ctx,check)!=0 ||
        memcmp(data,check,sizeof(data))!=0) {
        j->usable=0; j->owned_reservation=0; return PSC_J_IO;
    }
    j->record=*r; j->usable=1; return PSC_J_OK;
}
static int setup(psc_journal *j,psc_j_store s,uint64_t rev,psc_schedule sched) {
    if(!j) return 0;
    memset(j,0,sizeof(*j)); j->store=s;
    return s.load && s.commit && rev && valid_schedule(sched);
}
psc_j_rc psc_journal_open_current(psc_journal *j,psc_j_store s) {
    uint8_t data[PSC_JOURNAL_BYTES];
    if(!j) return PSC_J_INVALID;
    memset(j,0,sizeof(*j)); j->store=s;
    if(!s.load || !s.commit) return PSC_J_INVALID;
    int rc=s.load(s.ctx,data);
    if(rc==1) return PSC_J_ABSENT;
    if(rc==2) return PSC_J_CORRUPT;
    if(rc!=0) return PSC_J_IO;
    psc_j_record r;
    psc_j_rc d=psc_journal_decode(data,&r);
    if(d!=PSC_J_OK) return d;
    j->record=r; j->usable=1; return PSC_J_OK;
}
psc_j_rc psc_journal_open(psc_journal *j,psc_j_store s,uint64_t rev,psc_schedule sched) {
    if(!setup(j,s,rev,sched)) return PSC_J_INVALID;
    psc_j_rc rc=psc_journal_open_current(j,s);
    if(rc!=PSC_J_OK) return rc;
    if(j->record.revision!=rev || !same_schedule(j->record.schedule,sched)) {
        memset(&j->record,0,sizeof(j->record));
        j->usable=0; return PSC_J_MISMATCH;
    }
    return PSC_J_OK;
}
psc_j_rc psc_journal_provision(psc_journal *j,psc_j_store s,uint64_t rev,psc_schedule sched,uint64_t now) {
    uint8_t data[PSC_JOURNAL_BYTES];
    if(!setup(j,s,rev,sched) || !now) return PSC_J_INVALID;
    int rc=s.load(s.ctx,data);
    if(rc==0 || rc==2) return PSC_J_EXISTS;
    if(rc!=1) return PSC_J_IO;
    psc_j_record r={rev,sched,1,0,PSC_J_EMPTY,now};
    return store_record(j,&r);
}
psc_j_rc psc_journal_migrate(psc_journal *j,uint64_t rev,psc_schedule sched,uint64_t now) {
    if(!j || !j->usable || !now || !valid_schedule(sched) ||
       rev<=j->record.revision || j->record.generation>UINT64_MAX-2) return PSC_J_INVALID;
    if(j->record.state==PSC_J_RESERVED || j->owned_reservation) return PSC_J_BUSY;
    if((j->record.due_s>now && j->record.due_s-now>j->record.schedule.interval_s) ||
       (j->record.clock_anchor_s>now && j->record.clock_anchor_s-now>j->record.schedule.interval_s))
        return PSC_J_INVALID;
    psc_j_record r=j->record;
    r.revision=rev; r.schedule=sched; r.generation+=2;
    /* Preserve absolute consumed time and suppress pre-change slots. */
    if(now>r.due_s) r.due_s=now;
    if(r.clock_anchor_s>r.due_s) r.due_s=r.clock_anchor_s;
    r.state=PSC_J_WATERMARK; r.clock_anchor_s=now;
    return store_record(j,&r);
}
psc_j_rc psc_journal_confirm_clock(psc_journal *j,uint64_t now) {
    if(!j || !j->usable || !now || j->record.generation>UINT64_MAX-2)
        return PSC_J_INVALID;
    if(j->record.state==PSC_J_RESERVED || j->owned_reservation) return PSC_J_BUSY;
    /* Never declare a future consumed timestamp safe by rewriting history. */
    if(j->record.due_s>now && j->record.due_s-now>j->record.schedule.interval_s)
        return PSC_J_INVALID;
    psc_j_record r=j->record; r.clock_anchor_s=now; r.generation+=2;
    return store_record(j,&r);
}
psc_j_rc psc_journal_reset_corrupt(psc_journal *j,psc_j_store s,uint64_t rev,
                                    psc_schedule sched,uint64_t now) {
    uint8_t data[PSC_JOURNAL_BYTES];
    if(!setup(j,s,rev,sched) || !now || !s.archive_corrupt) return PSC_J_INVALID;
    int rc=s.load(s.ctx,data);
    if(rc==1) return PSC_J_ABSENT;
    if(rc!=0 && rc!=2) return PSC_J_IO;
    psc_j_record previous;
    if(rc==0 && psc_journal_decode(data,&previous)==PSC_J_OK) return PSC_J_EXISTS;
    if(s.archive_corrupt(s.ctx,rev)!=0) return PSC_J_IO;
    psc_j_record r={rev,sched,1,now,PSC_J_WATERMARK,now};
    return store_record(j,&r);
}
static psc_j_rc transition(psc_journal *j,psc_j_state state,uint64_t due) {
    if(!j || !j->usable || j->record.generation==UINT64_MAX) return PSC_J_INVALID;
    psc_j_record r=j->record; r.state=state; r.due_s=due; ++r.generation;
    return store_record(j,&r);
}
psc_j_rc psc_journal_recover(psc_journal *j) {
    if(!j || !j->usable) return PSC_J_INVALID;
    if(j->record.state!=PSC_J_RESERVED) return PSC_J_OK;
    if(j->owned_reservation) return PSC_J_BUSY;
    return transition(j,PSC_J_INTERRUPTED,j->record.due_s);
}
static uint64_t clock_advance_limit(psc_schedule sched) {
    /* Both operands are uint32_t. Widen BEFORE multiplying/adding so even
     * the largest valid interval and grace cannot wrap. */
    uint64_t span=UINT64_C(2)*sched.interval_s+sched.grace_s;
    return span>PSC_CLOCK_ADVANCE_FLOOR_S?span:PSC_CLOCK_ADVANCE_FLOOR_S;
}
psc_j_rc psc_journal_begin(psc_journal *j,psc_observation o,psc_result *out) {
    if(!out) return PSC_J_INVALID;
    *out=(psc_result){PSC_INVALID,0};
    if(!j || !j->usable) return PSC_J_INVALID;
    if(j->record.state==PSC_J_RESERVED) return PSC_J_BUSY;
    if(o.clock_valid && o.now_s!=0) {
        if((j->record.due_s>o.now_s &&
            j->record.due_s-o.now_s>j->record.schedule.interval_s) ||
           (j->record.clock_anchor_s>o.now_s &&
            j->record.clock_anchor_s-o.now_s>j->record.schedule.interval_s)) {
            *out=(psc_result){PSC_CLOCK_BACKWARD,0}; return PSC_J_OK;
        }
        if(o.now_s>j->record.clock_anchor_s &&
           o.now_s-j->record.clock_anchor_s>clock_advance_limit(j->record.schedule)) {
            *out=(psc_result){PSC_CLOCK_FORWARD,0}; return PSC_J_OK;
        }
    }
    o.last_reserved_due_s=j->record.due_s;
    psc_result d=psc_schedule_decide(j->record.schedule,o);
    if(d.decision!=PSC_READY) {
        /* Track fresh in-range time even if battery, busy, or timing forbid
         * a patrol. Invalid or backward samples cannot advance the anchor.
         * Coalesce writes; generation stays odd and due/state are unchanged. */
        if(o.clock_valid && o.now_s>j->record.clock_anchor_s &&
           o.now_s-j->record.clock_anchor_s>=PSC_CLOCK_CHECKPOINT_S) {
            if(j->record.generation>UINT64_MAX-2) return PSC_J_INVALID;
            psc_j_record checkpoint=j->record;
            checkpoint.clock_anchor_s=o.now_s; checkpoint.generation+=2;
            psc_j_rc saved=store_record(j,&checkpoint);
            if(saved!=PSC_J_OK) return saved;
        }
        *out=d; return PSC_J_OK;
    }
    if(j->record.generation==UINT64_MAX) return PSC_J_INVALID;
    psc_j_record reserved=j->record;
    reserved.state=PSC_J_RESERVED; reserved.due_s=d.due_s; reserved.generation++;
    if(o.now_s>reserved.clock_anchor_s) reserved.clock_anchor_s=o.now_s;
    psc_j_rc rc=store_record(j,&reserved);
    if(rc==PSC_J_OK) { j->owned_reservation=1; *out=d; }
    return rc;
}
psc_j_rc psc_journal_finish(psc_journal *j,uint64_t due,psc_j_state state) {
    if(!j || !j->usable || !j->owned_reservation || j->record.state!=PSC_J_RESERVED ||
        j->record.due_s!=due || (state!=PSC_J_COMPLETED && state!=PSC_J_FAILED &&
        state!=PSC_J_INTERRUPTED)) return PSC_J_INVALID;
    psc_j_rc rc=transition(j,state,due);
    if(rc==PSC_J_OK) j->owned_reservation=0;
    return rc;
}
