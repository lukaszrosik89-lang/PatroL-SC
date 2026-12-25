#!/usr/bin/env bash
# Host-only PatroL-SC scheduling, journal and evidence tests. No camera, no vendor data.
set -euo pipefail

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
REPO=$(cd "$HERE/.." && pwd)
SOURCE="$REPO/experimental/patrol-sc"
CC=${HOST_CC:-cc}
PYTHON=${HOST_PYTHON:-python3}
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

# Keep sanitizer errors fatal; a compiler/runtime lacking sanitizer support is a failure.
# Respect caller environment (e.g. diagnostic sandbox leak-detection settings).
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=1:halt_on_error=1}
export UBSAN_OPTIONS=${UBSAN_OPTIONS:-halt_on_error=1:print_stacktrace=1}
flags=(-std=c99 -O1 -g -Wall -Wextra -Werror -pedantic
       -fno-omit-frame-pointer -fno-sanitize-recover=all -fsanitize=address,undefined)

"$CC" "${flags[@]}" -o "$WORK/schedule_test" "$SOURCE/schedule.c" "$SOURCE/test_schedule.c"
"$WORK/schedule_test"
"$CC" "${flags[@]}" -o "$WORK/journal_test" "$SOURCE/schedule.c" "$SOURCE/journal.c" \
    "$SOURCE/journal_posix.c" "$SOURCE/test_journal.c"
"$WORK/journal_test"
(cd "$SOURCE" && "$PYTHON" -B -m unittest -v test_compat_check)
echo "patrol_sc_test: OK"
