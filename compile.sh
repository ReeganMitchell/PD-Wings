#!/bin/bash
set -e
export NCPU=`nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 1`
make clean && make -j${NCPU} all

