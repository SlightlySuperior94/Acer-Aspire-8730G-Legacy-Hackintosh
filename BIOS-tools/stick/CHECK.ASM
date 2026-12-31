; CHECK.COM: read-only file check for the Aspire 8730G BIOS stick. nasm -f bin CHECK.ASM -o CHECK.COM
; 1. BB2-113U.WPH must equal BB2-113.WPH except in the one changed record (D0F18-D4C1B), whose 16-bit sum must match.
; 2. OLD.ROM (this laptop's own chip) must equal BB2-113.WPH outside the areas that differ on every laptop.
; Exit code 0 = safe to go on, 1 = the chip differs, 2 = a file is missing or damaged. Never writes anything.
org 100h
BLK equ 4096
start:  mov sp,stk
        mov dx,m0
        call say
        mov dx,fstk
        call open
        mov [hs],ax
        mov dx,fmod
        call open
        mov [hu],ax
; ---- pass 1: stock against modified, 512 blocks of 4 KB
        xor bp,bp
p1:     mov bx,[hs]
        mov dx,ba
        call rd
        mov bx,[hu]
        mov dx,bb
        call rd
        mov si,ba
        mov di,bb
        mov cx,BLK
        cld
c1:     cmpsb
        jne d1
n1:     loop c1
        cmp bp,0D0h
        jb s1
        cmp bp,0D4h
        ja s1
        mov si,bb            ; add up blocks D0-D4 of the modified file
        mov cx,BLK/2
a1:     lodsw
        add [sumv],ax
        rol word [sumx],1
        xor [sumx],ax
        loop a1
s1:     inc bp
        cmp bp,512
        jb p1
        mov ax,[sumv]
        cmp ax,[wsum]
        jne bad1
        mov ax,[sumx]
        cmp ax,[wsumx]
        jne bad1
        mov dx,m1
        call say
; ---- pass 2: stock against this laptop's chip
        mov ax,4200h
        mov bx,[hs]
        xor cx,cx
        xor dx,dx
        int 21h
        mov dx,fold
        call open
        mov [ho],ax
        xor bp,bp
p2:     mov bx,[hs]
        mov dx,ba
        call rd
        mov bx,[ho]
        mov dx,bb
        call rd
        mov si,skip
kk2:     lodsw
        cmp ax,0FFFFh
        je q2
        cmp bp,ax
        lodsw
        jb kk2
        cmp bp,ax
        jb s2                ; inside a skipped area
        jmp kk2
q2:     mov si,ba
        mov di,bb
        mov cx,BLK/2
        repe cmpsw
        je s2
        inc word [nbad]
        cmp word [nbad],8
        ja s2
        mov dx,md
        call say
        mov ax,bp
        call hex3
        mov dx,mz
        call say
s2:     inc bp
        cmp bp,512
        jb p2
        cmp word [nbad],0
        jne bad2
        mov dx,m2
        call say
        mov ax,4C00h
        int 21h
d1:     ; a differing byte: allowed only in D0F18-D4C1B. offset = 4095-(cx-1)
        push ax
        mov ax,BLK
        sub ax,cx            ; offset in block
        cmp bp,0D0h
        jb d1x
        ja d1a
        cmp ax,0F18h
        jae d1o
        jmp d1x
d1a:    cmp bp,0D4h
        ja d1x
        jb d1o
        cmp ax,0C1Dh
        jae d1x
d1o:    pop ax
        jmp n1
d1x:    pop ax
bad1:   mov dx,e1
        jmp fail2
bad2:   mov dx,e2
        call say
        mov ax,4C01h
        int 21h
fail2:  call say
        mov ax,4C02h
        int 21h
open:   mov [cur],dx
        mov ax,3D00h
        int 21h
        jnc ok
        mov dx,e3
        call say
        mov si,[cur]
o1:     lodsb
        or al,al
        jz o2
        mov dl,al
        mov ah,2
        int 21h
        jmp o1
o2:     mov dx,crlf
        jmp fail2
ok:     ret
rd:     mov ah,3Fh
        mov cx,BLK
        int 21h
        jc short1
        cmp ax,BLK
        jne short1
        ret
short1: mov dx,e4
        jmp fail2
say:    mov ah,9
        int 21h
        ret
hex3:   mov cx,3
        shl ax,4
h1:     rol ax,4
        push ax
        and al,15
        cmp al,10
        sbb al,69h
        das
        mov dl,al
        mov ah,2
        int 21h
        pop ax
        loop h1
        ret
; first block, end block (4 KB blocks) of the areas each laptop keeps for itself
skip:   dw 020h,030h         ; 20000-2FFFF, never touched by Acer's flasher
        dw 04Fh,051h         ; 4F000-50FFF, serial number and names
        dw 180h,1A0h         ; 180000-19FFFF, saved settings
        dw 0FFFFh
fstk:     db 'BB2-113.WPH',0
fmod:     db 'BB2-113U.WPH',0
fold:     db 'OLD.ROM',0
m0:     db 'Checking the files. This only reads them.',13,10,'$'
m1:     db 'Unlocked BIOS file: good, no damage from copying.',13,10,'$'
m2:     db 'Your own chip copy: matches Acer BIOS 1.13. Good.',13,10,'$'
md:     db '  Your chip differs from Acer 1.13 at $'
mz:     db '000',13,10,'$'
e1:     db 'STOP: a BIOS file on this stick is damaged. Copy the stick again.',13,10,'$'
e2:     db 'STOP: this laptop',27h,'s BIOS is not the plain 1.13 this file was made for.',13,10
        db 'Do not flash. See the guide, and keep OLD.ROM private.',13,10,'$'
e3:     db 'STOP: missing file $'
e4:     db 'STOP: a file is too short.'
crlf:   db 13,10,'$'
sumv:   dw 0
sumx:   dw 0
wsum:   dw 0F7CBh
wsumx:  dw 0FA45h
nbad:   dw 0
section .bss
cur:    resw 1
hs:     resw 1
hu:     resw 1
ho:     resw 1
ba:     resb BLK
bb:     resb BLK
        resb 512
stk:
