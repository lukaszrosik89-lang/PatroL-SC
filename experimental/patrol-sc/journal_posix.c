/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200809L
#include "journal_posix.h"
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <time.h>
#include <string.h>
#define JNAME "patrol.journal"
static int posix_load(void *ctx,uint8_t out[PSC_JOURNAL_BYTES]) {
    psc_j_posix *s=ctx;
    int fd=openat(s->dirfd,JNAME,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0) return errno==ENOENT?1:-1;
    struct stat st;
    if(fstat(fd,&st)<0) {close(fd);return -1;}
    if(!S_ISREG(st.st_mode) || st.st_size!=(off_t)PSC_JOURNAL_BYTES) {close(fd);return 2;}
    size_t off=0;
    while(off<PSC_JOURNAL_BYTES) {
        ssize_t n=read(fd,out+off,PSC_JOURNAL_BYTES-off);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) { close(fd); return n==0?2:-1; }
        off+=(size_t)n;
    }
    uint8_t extra; ssize_t n;
    do {n=read(fd,&extra,1);}while(n<0 && errno==EINTR);
    int cl=close(fd);
    if(n<0||cl<0) return -1;
    return n==0?0:2;
}
static int posix_commit(void *ctx,const uint8_t data[PSC_JOURNAL_BYTES]) {
    psc_j_posix *s=ctx;
    struct timespec ts;
    if(clock_gettime(CLOCK_MONOTONIC,&ts)<0) return -1;
    char tmp[100]; int fd=-1;
    for(unsigned i=0;i<16;++i) {
        int n=snprintf(tmp,sizeof(tmp),".patrol.tmp.%ld.%jd.%ld.%u",(long)getpid(),
            (intmax_t)ts.tv_sec,ts.tv_nsec,i);
        if(n<0 || (size_t)n>=sizeof(tmp)) return -1;
        fd=openat(s->dirfd,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
        if(fd>=0) break;
        if(errno!=EEXIST) return -1;
    }
    if(fd<0) return -1;
    size_t off=0; int ok=1;
    while(off<PSC_JOURNAL_BYTES) {
        ssize_t n=write(fd,data+off,PSC_JOURNAL_BYTES-off);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) { ok=0;break; }
        off+=(size_t)n;
    }
    if(ok && fsync(fd)<0) ok=0;
    if(close(fd)<0) ok=0;
    if(!ok || renameat(s->dirfd,tmp,s->dirfd,JNAME)<0) {
        /* Only remove the exclusively created temporary file in our store. */
        (void)unlinkat(s->dirfd,tmp,0);
        return -1;
    }
    /* A failure here is ambiguous: no motor/recording action is allowed. */
    return fsync(s->dirfd)==0?0:-1;
}
static int posix_archive_corrupt(void *ctx,uint64_t revision) {
    psc_j_posix *s=ctx;
    struct stat st;
    if(fstatat(s->dirfd,JNAME,&st,AT_SYMLINK_NOFOLLOW)!=0 || !S_ISREG(st.st_mode))
        return -1;
    char archived[96];
    int n=snprintf(archived,sizeof(archived),"patrol.journal.corrupt.%" PRIu64,revision);
    if(n<0 || (size_t)n>=sizeof(archived)) return -1;
    int fd=openat(s->dirfd,JNAME,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0) return -1;
    int synced=fsync(fd); int closed=close(fd);
    if(synced!=0 || closed!=0) return -1;
    /* A hard link preserves the exact original inode before atomic replace.
     * Never overwrite even an existing archive; fail closed on collision. */
    if(linkat(s->dirfd,JNAME,s->dirfd,archived,0)!=0) return -1;
    return fsync(s->dirfd)==0?0:-1;
}
psc_j_store psc_j_posix_store(psc_j_posix *s) {
    return (psc_j_store){s,posix_load,posix_commit,posix_archive_corrupt};
}
