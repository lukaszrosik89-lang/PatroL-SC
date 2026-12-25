/* SPDX-License-Identifier: MIT
 * Host reference adapter; not validated on camera SD or flash.
 */
#ifndef PATROL_SC_JOURNAL_POSIX_H
#define PATROL_SC_JOURNAL_POSIX_H
#include "journal.h"
/* dirfd is an open, private, owner-managed directory.
 * The caller must enforce a single writer and prevent external modification.
 * Files are named "patrol.journal" and short-lived private temp files.
 * A close/rename/fsync failure is reported as an unknown commit. */
typedef struct { int dirfd; } psc_j_posix;
psc_j_store psc_j_posix_store(psc_j_posix *);
#endif
