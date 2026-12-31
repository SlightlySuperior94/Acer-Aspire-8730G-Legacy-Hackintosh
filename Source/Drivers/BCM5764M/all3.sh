# all3.sh <drv dir> <out>: the three slices
set -e; cd /tmp/leo; O=$2; mkdir -p $O; [ $1 = drv ] || { mv drv drv.keep; cp -r $1 drv; }
X=/tmp/leo/xnu106; S=/opt/build/kx/t/stub
INC="-I$S -I/tmp/leo/inc62 -I$X/iokit -I$X/libkern -I$X/bsd -I$X/osfmk -I$X/pexpert -I$X/EXTERNAL_HEADERS -I$X/osfmk/libsa -isystem /usr/lib/llvm-18/lib/clang/18/include"
clang++-18 -target x86_64-apple-macosx10.6 -mkernel -fapple-kext -fno-use-cxa-atexit -fno-register-global-dtors-with-atexit -mllvm -disable-atexit-based-global-dtor-lowering -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-exceptions -fno-rtti -fno-builtin -fno-common -fno-stack-protector -fno-jump-tables -mno-red-zone -mno-sse -mno-mmx -msoft-float -nostdinc -nostdinc++ -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT -D__MACH__ -std=gnu++98 -O2 -w $INC -c drv/u64.cpp -o $O/64.o
sh mk32.sh $O/leo32 10.5 /tmp/leo/xnu /tmp/leo/inc "-DLEO105 -D__MBUF_TRANSITION_ -Di386" leo
sh mk32.sh $O/sl32 10.6 /tmp/leo/xnu106 /tmp/leo/inc62 "-Di386" plain
[ $1 = drv ] || { rm -rf drv; mv drv.keep drv; }
ls -la $O
