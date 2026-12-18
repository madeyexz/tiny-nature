#!/usr/bin/env bash
set -euo pipefail
g++ -std=c++17 -O2 -ffast-math -msse4.1 -ffp-contract=off \
    -fno-exceptions -fno-rtti -ffreestanding -fno-stack-protector \
    -fno-asynchronous-unwind-tables -nostdlib -static -s \
    -Wl,-z,noseparate-code,--build-id=none -Wall -Wextra -o arbor "$@" wind.cpp
