cd /tmp/leo
# vt.sh <name> <target> <xnu> <inc> <defs>
S=/opt/build/kx/t/stub; X=$3
I="-I$S -I$4 -I$X/iokit -I$X/libkern -I$X/bsd -I$X/osfmk -I$X/osfmk/libsa -I$X/pexpert -I$X/EXTERNAL_HEADERS -isystem /usr/lib/llvm-18/lib/clang/18/include"
F="-target $2 -mkernel -fapple-kext -nostdinc -nostdinc++ -fno-builtin -fno-common -fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-register-global-dtors-with-atexit -mllvm -disable-atexit-based-global-dtor-lowering -fno-stack-protector -fno-jump-tables -fno-asynchronous-unwind-tables -fno-unwind-tables -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -D__MACH__ -std=gnu++98 -O2 -w $5"
clang++-18 $F $I -Xclang -fdump-vtable-layouts -c drv/leo.cpp -o $1.o > $1.vt 2>$1.err || grep -m8 error $1.err
python3 -I - $1.vt <<'P'
import re,sys
t=open(sys.argv[1]).read(); d={}
for m in re.finditer(r"^Vtable for '([^']+)' \((\d+) entries\)\.\n(.*?)(?=^Vtable|\Z)",t,re.M|re.S): d.setdefault(m[1],(int(m[2]),m[3]))
c=d.get('org_acer8730g_BCM5764M'); print(sys.argv[1],{k:v[0] for k,v in d.items()})
if c: print([x for x in re.findall(r"^\s+(\d+) \| (.*org_acer8730g.*)$",c[1],re.M) if int(x[0])>300][:20]); print('last:',re.findall(r"^\s+(\d+) \| (.*)$",c[1],re.M)[-2:])
P
