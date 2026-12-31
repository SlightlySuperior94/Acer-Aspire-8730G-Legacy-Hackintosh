#!/bin/sh
# makes the two DOS programs again, with NASM (https://www.nasm.us)
set -e; cd "$(dirname "$0")"
nasm -f bin CHECK.ASM -o CHECK.COM
nasm -f bin READCHIP.ASM -o READCHIP.COM
