#!/usr/bin/env bash
# Android native test. Use an isolated fixture and avoid touching real packages.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .work/package-test
printf 'test "$1" = 3\n' > .work/package-test/on-update.sh
clang --target=aarch64-linux-android35 -std=gnu11 -O2 -Wall -Wextra -Werror -L/system/lib64 \
 tests/update-events.c -lbinder_ndk -ldl -o .work/check-updates
cd .work
./check-updates
