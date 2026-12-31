# mk32.sh <out> <macos> <xnu> <inc> <defs> <leo|plain>: i386 MH_OBJECT kext slice
set -e; cd /tmp/leo; O=$1; X=$3; S=/opt/build/kx/t/stub; ID=org.acer8730g.BCM5764M; VER=1.0.2
I="-I$S -I$4 -I$X/iokit -I$X/libkern -I$X/bsd -I$X/osfmk -I$X/osfmk/libsa -I$X/libsa -I$X/pexpert -I$X/EXTERNAL_HEADERS -isystem /usr/lib/llvm-18/lib/clang/18/include"
{ cat drv/leo.cpp; cat <<C
#include <mach/mach_types.h>
#include <mach/kmod.h>
extern "C" {
extern kern_return_t OSRuntimeInitializeCPP(kmod_info_t *, void *);
extern kern_return_t OSRuntimeFinalizeCPP(kmod_info_t *, void *);
C
if [ $6 = leo ]; then echo 'static __attribute__((used)) kern_return_t bcm_start(kmod_info_t *ki, void *d) { return OSRuntimeInitializeCPP(ki, d); }
static __attribute__((used)) kern_return_t bcm_stop(kmod_info_t *ki, void *d) { return OSRuntimeFinalizeCPP(ki, d); }'
else echo 'static __attribute__((used)) kern_return_t bcm_start(kmod_info_t *, void *) { return KERN_SUCCESS; }
static __attribute__((used)) kern_return_t bcm_stop(kmod_info_t *, void *) { return KERN_SUCCESS; }'; fi
echo '}'; } > drv/u32.cpp
F="-target i386-apple-macos$2 -mkernel -fapple-kext -static -nostdlib -nostdinc -nostdinc++ -fno-builtin -fno-common -fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-register-global-dtors-with-atexit -fno-stack-protector -fno-jump-tables -fno-asynchronous-unwind-tables -fno-unwind-tables -fallow-unsupported -mno-sse -mno-mmx -msoft-float -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -D__MACH__ -std=gnu++98 -Os -w $5"
clang++-18 $F $I -S drv/u32.cpp -o $O.s
python3 -I - $O.s $ID $VER > $O.n.s <<'P'
import sys,re
lines=open(sys.argv[1]).read().split('\n'); out=[]; skip=had=False
for l in lines:
    if re.match(r'\s*\.cfi_',l): continue
    if 'Begin function register_call_dtors' in l: skip=had=True; continue
    if skip:
        if 'End function' in l: skip=False
        continue
    if l.strip() in ('.long\tl_register_call_dtors','.weak_reference ___dso_handle'): continue
    if re.match(r'\s*\.(build_version|macosx_version_min|ios_version)',l): continue
    out.append(l)
t='\n'.join(out); assert '___cxa_atexit' not in t and 'register_call_dtors' not in t
if had: t=t.replace('.subsections_via_symbols','\t.section\t__TEXT,__destructor\n\t.p2align\t2, 0x0\n\t.long\tl_call_dtors\n.subsections_via_symbols')
print(t)
i,v=sys.argv[2],sys.argv[3]
print('\t.section\t__DATA,__data\n\t.globl\t_kmod_info\n\t.p2align\t2\n_kmod_info:\n\t.long\t0\n\t.long\t1\n\t.long\t0xffffffff')
for s in (i,v): print('\t.ascii\t"%s"\n\t.space\t%d'%(s,64-len(s)))
print('\t.long\t0xffffffff\n\t.long\t0\n\t.long\t0\n\t.long\t0\n\t.long\t0\n\t.long\t__ZL9bcm_startP9kmod_infoPv\n\t.long\t__ZL8bcm_stopP9kmod_infoPv')
P
clang-18 -target i386-apple-macos$2 -c $O.n.s -o $O
llvm-objdump-18 --macho --private-headers $O | grep -E "cmd |sectname|filetype" | tr '\n' ' '; echo; llvm-nm-18 -g --defined-only $O | grep -v "8730g\|8730G" | head
