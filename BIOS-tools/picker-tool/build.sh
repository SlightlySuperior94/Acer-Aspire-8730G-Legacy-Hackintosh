#!/bin/sh
# clang + lld-link, no SDK. T=1: test build (test.h, settings memory from a file)
set -e; cd "$(dirname "$0")"
CF="-ffreestanding -fno-builtin -fshort-wchar -mno-red-zone -mno-sse -mno-mmx -fno-stack-protector -O1 -Wall -Wextra ${T:+-DTEST}"; N=${N:-BIOSSettings-8730G}
clang -target x86_64-unknown-windows $CF -c BIOSSettings.c -o x64.obj
lld-link /subsystem:efi_application /entry:efi_main /nodefaultlib /Brepro /out:$N.efi x64.obj; rm -f x64.obj; md5sum $N.efi
