"""Minimal LH5 (-lh5-, 8K window) decoder, written for Phoenix LZINT module payloads."""
class Bits:
    def __init__(s,d): s.d=d; s.p=0; s.buf=0; s.n=0
    def peek(s,k):
        while s.n<k:
            s.buf=(s.buf<<8)|(s.d[s.p] if s.p<len(s.d) else 0); s.p+=1; s.n+=8
        return (s.buf>>(s.n-k))&((1<<k)-1)
    def get(s,k):
        if k==0: return 0
        v=s.peek(k); s.n-=k; s.buf&=(1<<s.n)-1; return v
def make_table(lens):
    # canonical Huffman -> dict of (length,code)->symbol, decoded bit by bit via tree
    maxl=max(lens) if lens else 0; code=0; tree={}
    for l in range(1,maxl+1):
        for sym,ln in enumerate(lens):
            if ln==l: tree[(l,code)]=sym; code+=1
        code<<=1
    return tree,maxl
def decode_sym(b,tab):
    tree,maxl=tab; code=0
    for l in range(1,maxl+1):
        code=(code<<1)|b.get(1)
        if (l,code) in tree: return tree[(l,code)]
    raise ValueError('bad huffman code')
def read_pt(b,nn,nbit,special):
    n=b.get(nbit)
    if n==0:
        c=b.get(nbit); return ('const',c)
    lens=[0]*nn; i=0
    while i<n:
        c=b.get(3)
        if c==7:
            while b.get(1): c+=1
        lens[i]=c; i+=1
        if i==special:
            i+=b.get(2)
    return make_table(lens)
def read_c(b,pt):
    NC=510; n=b.get(9)
    if n==0:
        c=b.get(9); return ('const',c)
    lens=[0]*NC; i=0
    while i<n:
        c=pt[1] if pt[0]=='const' else decode_sym(b,pt)
        if c<=2:
            if c==0: r=1
            elif c==1: r=b.get(4)+3
            else: r=b.get(9)+20
            i+=r
        else:
            lens[i]=c-2; i+=1
    return make_table(lens)
def sym(b,t): return t[1] if t[0]=='const' else decode_sym(b,t)
def lh5_decode(data,outlen,dicbit=13):
    NP=dicbit+1; PBIT=4 if dicbit<=13 else 5
    b=Bits(data); out=bytearray(); 
    while len(out)<outlen:
        blk=b.get(16)
        pt=read_pt(b,19,5,3); ct=read_c(b,pt); pp=read_pt(b,NP,PBIT,-1)
        for _ in range(blk):
            if len(out)>=outlen: break
            c=sym(b,ct)
            if c<256: out.append(c)
            else:
                ln=c-256+3; p=sym(b,pp)
                if p>1: p=(1<<(p-1))+b.get(p-1)
                src=len(out)-p-1
                for k in range(ln):
                    out.append(out[src+k] if src+k>=0 else 0x20)
    return bytes(out[:outlen])
