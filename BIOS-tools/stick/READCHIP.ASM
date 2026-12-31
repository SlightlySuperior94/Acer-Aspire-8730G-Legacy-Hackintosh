; READCHIP.COM: copies the Aspire 8730G's 2 MB BIOS chip to OLD.ROM. nasm -f bin READCHIP.ASM -o READCHIP.COM
; Reads the chip as plain memory (FFE00000-FFFFFFFF). Sends no command to the chip or the EC.
; Every line goes to the screen and to BACKUP.LOG, which is closed after each line, so a hang still leaves the last step.
; Exit code 0 = OLD.ROM is complete and checked, 1 = stopped, 2 = a full OLD.ROM was already there.
cpu 386
org 100h
PCE equ 16384
NCH equ 128
start:  mov sp,stk
        cld
        mov ax,2524h             ; a failing stick gives an error code, not DOS's Abort/Retry question
        mov dx,i24
        int 21h
        mov dx,flog
        mov ah,3Ch               ; start a new log
        xor cx,cx
        int 21h
        jc nolog
        mov bx,ax
        mov ah,3Eh
        int 21h
        jmp go1
nolog:  mov byte [logok],0
        mov si,enolog
        call say
go1:    mov si,m0
        call say
        mov ah,2Ah               ; date and time, DOS version, free space
        int 21h
        mov ax,cx
        mov di,tdate
        call dec4
        inc di
        mov al,dh
        call dec2
        inc di
        mov al,dl
        call dec2
        mov ah,2Ch
        int 21h
        inc di
        mov al,ch
        call dec2
        inc di
        mov al,cl
        call dec2
        mov ah,30h
        int 21h
        push ax
        add al,'0'
        mov [tdos],al
        pop ax
        mov al,ah
        mov di,tdos+2
        call dec2
        mov ah,36h
        xor dl,dl
        int 21h
        mul bx                   ; sectors per cluster * free clusters (no carry on this small stick)
        mul cx
        shrd ax,dx,10
        shr dx,10
        mov di,tfree
        call hex4
        mov si,m1
        call say
; ---- an OLD.ROM that is already there
        mov ax,3D00h
        mov dx,fold
        int 21h
        jc noold
        mov bx,ax
        mov ax,4202h
        xor cx,cx
        xor dx,dx
        int 21h
        push ax
        push dx
        mov ah,3Eh
        int 21h
        pop dx
        pop ax
        cmp dx,20h
        jne part
        or ax,ax
        jne part
        mov si,mhave
        call say
        mov ax,4C02h
        int 21h
part:   mov si,mpart
        call say
        mov ah,41h
        mov dx,fold
        int 21h
        mov si,edel
        jc errdos
noold:
; ---- processor mode, A20, chipset registers
        smsw ax
        mov si,ev86
        test al,1
        jnz stop
        call a20ok
        je a20good
%ifndef NOA20
        in al,92h
        or al,2
        and al,0FEh
        out 92h,al
        call a20ok
        je a20good
        mov ax,2401h
        int 15h
%endif
        call a20ok
        mov si,ea20
        jne stop
a20good:
        mov eax,8000F800h        ; read only: LPC bridge ID and its flash decode settings
        mov di,tlpc
        call pci
        mov eax,8000F8D0h
        mov di,td0
        call pci
        mov eax,8000F8D8h
        mov di,td8
        call pci
        mov si,m2
        call say
; ---- first look at the chip
        mov si,m3
        call say
        mov esi,0FFFFFFF0h
        mov di,ba
        mov cx,4
        call chip
        mov si,ba
        mov di,ttop
        mov cx,16
tp:     lodsb
        call hex2
        inc di
        loop tp
        mov si,m4
        call say
; ---- copy
        mov ah,3Ch
        xor cx,cx
        mov dx,ftmp
        int 21h
        mov si,ecre
        jc errdos
        mov [h],ax
        mov si,m5
        call say
        xor bp,bp
cp1:    call src
        mov di,ba
        call chip
        call src
        mov di,bb
        call chip
        call same
        mov si,echg
        jne stop
        mov di,ba                ; a piece with nothing in it (one value all through)?
        mov cx,PCE/2
        mov ax,[di]
        repe scasw
        jne nff
        inc word [nff_]
nff:    mov si,ba
        mov cx,PCE/4
sm:     lodsd
        add [sum],eax
        loop sm
        mov ah,40h
        mov bx,[h]
        mov cx,PCE
        mov dx,ba
        int 21h
        mov si,ewr
        jc errdos
        cmp ax,PCE
        mov si,efull
        jne stop
        test bp,3
        jnz nd
        mov dl,'.'
        mov ah,2
        int 21h
nd:     inc bp
        cmp bp,NCH
        jb cp1
        mov ah,3Eh
        mov bx,[h]
        int 21h
        mov si,ewr
        jc errdos
        call nl
        mov si,eff
        cmp word [nff_],100
        ja stop
; ---- read the file back and compare it with the chip
        mov si,m6
        call say
        mov ax,3D00h
        mov dx,ftmp
        int 21h
        mov si,erd
        jc errdos
        mov [h],ax
        xor bp,bp
vf1:    mov ah,3Fh
        mov bx,[h]
        mov cx,PCE
        mov dx,ba
        int 21h
        mov si,erd
        jc errdos
        call src
        mov di,bb
        call chip
        call same
        mov si,ecmp
        jne stop
        test bp,3
        jnz ne_
        mov dl,'.'
        mov ah,2
        int 21h
ne_:    inc bp
        cmp bp,NCH
        jb vf1
        mov ah,3Eh
        mov bx,[h]
        int 21h
        call nl
        mov ah,56h               ; only a complete, checked copy gets the name OLD.ROM
        mov dx,ftmp
        mov di,fold
        int 21h
        mov si,eren
        jc errdos
        mov eax,[sum]
        mov di,tsum
        call hex8
        mov si,m7
        call say
        mov ax,4C00h
        int 21h
; ---- stops
errdos: push si
        mov di,tcode
        call hex2
        pop si
        call say
        mov si,mcode
stop:
        call say
        mov si,mend
        call say
        cmp byte [logok],0
        je ex1
        mov si,mend2
        call say
ex1:        mov ax,4C01h
        int 21h
; ---- helpers
i24:    mov al,3
        iret
src:    movzx esi,bp             ; chip address of piece bp
        shl esi,14
        add esi,0FFE00000h
        mov cx,PCE/4
        ret
same:   mov si,ba
        mov di,bb
        mov cx,PCE/4
        repe cmpsd
        ret
chip:   pushf                    ; copy cx dwords from linear esi to ds:di
        cli
        call flat
ch1:    mov eax,[fs:esi]
        mov [di],eax
        add esi,4
        add di,4
        dec cx
        jnz ch1
        popf
        ret
flat:   push eax                 ; give FS a 4 GB limit, interrupts are off
        push bx
        xor eax,eax
        mov ax,ds
        shl eax,4
        add eax,gdt
        mov [gdtr+2],eax
        lgdt [gdtr]
        mov eax,cr0
        or al,1
        mov cr0,eax
        jmp short fl1
fl1:    mov bx,8
        mov fs,bx
        and al,0FEh
        mov cr0,eax
        jmp short fl2
fl2:    xor bx,bx
        mov fs,bx
        pop bx
        pop eax
        ret
a20ok:  pushf                    ; ZF set if the memory above 1 MB is separate (A20 on). Writes only its own variable.
        cli
        call flat
        xor esi,esi
        mov si,ds
        shl esi,4
        add esi,a20v
        mov eax,[fs:esi+100000h]
        not eax
        mov [a20v],eax
        cmp eax,[fs:esi+100000h]
        je a2
        popf
        cmp ax,ax
        ret
a2:     popf
        or sp,sp
        ret
pci:    mov dx,0CF8h
        out dx,eax
        mov dx,0CFCh
        in eax,dx
hex8:   push eax
        shr eax,16
        call hex4
        pop eax
hex4:   push ax
        mov al,ah
        call hex2
        pop ax
hex2:   push ax
        shr al,4
        call hx
        pop ax
hx:     and al,15
        cmp al,10
        sbb al,69h
        das
        stosb
        ret
dec4:   push dx
        xor dx,dx
        push bx
        mov bx,100
        div bx
        pop bx
        push dx
        call dec2
        pop ax
        pop dx
dec2:   aam
        add ax,3030h
        xchg al,ah
        stosw
        ret
nl:     mov si,crlf
; say: ds:si = text ending in 0, to the screen and to the end of the log
say:    pusha
        mov dx,si
        xor cx,cx
s1:     lodsb
        or al,al
        jz s2
        inc cx
        jmp s1
s2:     mov bx,1
        mov ah,40h
        int 21h
        cmp byte [logok],0
        je s3
        push dx
        push cx
        mov ax,3D01h
        mov dx,flog
        int 21h
        mov bx,ax
        pop cx
        pop dx
        jc s3
        push cx
        push dx
        mov ax,4202h
        xor cx,cx
        xor dx,dx
        int 21h
        pop dx
        pop cx
        mov ah,40h
        int 21h
        mov ah,3Eh
        int 21h
s3:     popa
        ret
align 4
gdt:    dq 0
        dw 0FFFFh,0
        db 0,92h,0CFh,0
gdtr:   dw 15
        dd 0
sum:    dd 0
a20v:   dd 0
h:      dw 0
nff_:   dw 0
logok:  db 1
flog:   db 'BACKUP.LOG',0
fold:   db 'OLD.ROM',0
ftmp:   db 'OLD.TMP',0
crlf:   db 13,10,0
m0:     db 'Copying this laptop',39,'s BIOS chip to OLD.ROM. This only reads the chip.',13,10,0
m1:     db 'BACKUP version 2, '
tdate:  db '0000-00-00 00:00, DOS '
tdos:   db '0.00, free KB (hex) '
tfree:  db '0000',13,10,0
mhave:  db 'There is already a complete OLD.ROM on this stick, so it was kept.',13,10
        db 'For a new copy type  REN OLD.ROM OLD1.ROM  and then BACKUP.',13,10,0
mpart:  db 'Removing an unfinished OLD.ROM from an earlier try.',13,10,0
m2:     db 'Memory access is ready. Chipset: '
tlpc:   db '00000000 D0='
td0:    db '00000000 D8='
td8:    db '00000000',13,10,0
m3:     db 'Step 1 of 3: first look at the chip.',13,10,0
m4:     db 'Last 16 bytes: '
ttop:   db '00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 ',13,10,0
m5:     db 'Step 2 of 3: copying 2 MB. Leave the stick in.',13,10,0
m6:     db 'Step 3 of 3: comparing the copy with the chip.',13,10,0
m7:     db 'Done. OLD.ROM is complete, 2097152 bytes, sum '
tsum:   db '00000000',13,10,0
enolog: db 'Note: BACKUP.LOG cannot be written. The stick may be write-protected or full.',13,10,0
ev86:   db 'STOP: a memory manager is running. Start the laptop from this stick itself.',13,10,0
ea20:   db 'STOP: memory above 1 MB cannot be reached, so the chip cannot be read.',13,10,0
echg:   db 13,10,'STOP: the chip gave different data when read twice, so the copy is not safe.',13,10,0
eff:    db 'STOP: the chip reads as empty, so DOS cannot see it on this laptop.',13,10,0
ecre:   db 'STOP: the file OLD.TMP cannot be made on the stick.',13,10,0
edel:   db 'STOP: the unfinished OLD.ROM cannot be removed.',13,10,0
ewr:    db 13,10,'STOP: writing to the stick failed.',13,10,0
efull:  db 13,10,'STOP: the stick is full.',13,10,0
erd:    db 13,10,'STOP: the copy cannot be read back from the stick.',13,10,0
ecmp:   db 13,10,'STOP: the copy on the stick does not match the chip.',13,10,0
eren:   db 'STOP: OLD.TMP cannot be renamed to OLD.ROM.',13,10,0
mcode:  db 'DOS error code (hex): '
tcode:  db '00',13,10,0
mend:   db 'Nothing on the laptop was changed. Do not use FLASH.',13,10,0
mend2:  db 'The lines above are saved on the stick in BACKUP.LOG.',13,10,0
align 16
section .bss
ba:     resb PCE
bb:     resb PCE
        resb 1024
stk:
