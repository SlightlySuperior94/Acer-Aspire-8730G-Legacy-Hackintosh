import struct,sys
b=bytearray(open(sys.argv[1],'rb').read()); m,ct,cs,ft,n,sz,fl=struct.unpack_from('<7I',b); assert m==0xfeedface and ft==1
p=28; out=b''; k=0
for _ in range(n):
    c,l=struct.unpack_from('<2I',b,p)
    if c not in (0x24,0x32): out+=bytes(b[p:p+l]); k+=1
    p+=l
b[28:28+sz]=out+b'\0'*(sz-len(out)); struct.pack_into('<2I',b,16,k,len(out)); open(sys.argv[1],'wb').write(b)
