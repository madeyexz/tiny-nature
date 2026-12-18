#!/usr/bin/env bash
set -euo pipefail
gcc -O2 -ffast-math -msse4.1 -nostdlib -static -s \
    -Wl,-z,noseparate-code,--build-id=none -o pelagic pelagic.c
