#!/bin/bash
# build.sh: builds default.xex. XSDK = the SDK's folder, XSDK_GCC = the folder of its compiler
set -e; cd "$(dirname "$0")"
XSDK=${XSDK:-$HOME/xsdk}; XSDK_GCC=${XSDK_GCC:-$HOME/xsdk-gcc}; J=${J:-$(nproc)}; P=$XSDK_GCC/bin/powerpc-xsdk-elf-
[ -x ${P}g++ ] || { echo "compiler not found: ${P}g++ (set XSDK_GCC)"; exit 1; }; [ -f $XSDK/cmake/xsdk.cmake ] || { echo "xsdk not found in $XSDK (set XSDK)"; exit 1; }
[ -f boot.elf ] || { echo "boot.elf not found: the game's program, taken from your own copy (see LEIA-ME.txt)"; exit 1; }
if [ ! -f gen/table.c ] || [ boot.elf -nt gen/table.c ] || [ recomp.py -nt gen/table.c ] || [ hooks.py -nt gen/table.c ] || [ emit.py -nt gen/table.c ]; then mkdir -p gen; python3 recomp.py boot.elf gen; python3 nids.py; fi
F="-mcpu=cell -fno-pic -O2 -w -fno-strict-aliasing -fwrapv -ffp-contract=off -fno-math-errno -fno-delete-null-pointer-checks -isystem $XSDK/include"
bash twin.sh build360-twin ${P}gcc "${P}g++ -fno-exceptions -fno-rtti" ${P}ld ${P}objcopy ${P}nm "$F" $J
cmake -DCMAKE_TOOLCHAIN_FILE=$XSDK/cmake/xsdk.cmake -DCMAKE_BUILD_TYPE=Release -B build360 && cmake --build build360 -j$J
ls -la build360/default.xex
