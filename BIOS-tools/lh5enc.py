"""lh5 encoder (8 KB window, ar002 bit format). Iterated optimal parse, so output is usually a bit smaller than Phoenix's own."""
import heapq
from collections import Counter
NC,NT,NP=510,19,14
class W:
    def __init__(s): s.v=0; s.n=0
    def put(s,v,k):
        assert 0<=v<(1<<k) or k==0
        s.v=(s.v<<k)|v; s.n+=k
    def done(s):
        pad=(-s.n)%8; return ((s.v<<pad).to_bytes((s.n+pad)//8,'big'))
def lens_of(freq,n,maxl=16):
    f={i:c for i,c in freq.items() if c}
    if len(f)<2: return None,(next(iter(f)) if f else 0)
    # package-merge for a length limit
    items=sorted((c,i) for i,c in f.items()); pk=[]
    base=[(c,(i,)) for c,i in items]; cur=base
    for _ in range(maxl-1):
        pairs=[(cur[k][0]+cur[k+1][0],cur[k][1]+cur[k+1][1]) for k in range(0,len(cur)-1,2)]
        cur=list(heapq.merge(base,pairs,key=lambda x:x[0]))
    L=[0]*n
    for c,t in cur[:2*len(items)-2]:
        for i in t: L[i]+=1
    return L,None
def codes(L):
    code=0; r={}
    for l in range(1,17):
        for s,x in enumerate(L):
            if x==l: r[s]=(code,l); code+=1
        code<<=1
    return r
def put_pt(w,L,const,n,nbit,special):
    if L is None: w.put(0,nbit); w.put(const,nbit); return
    while n>0 and L[n-1]==0: n-=1
    w.put(n,nbit); i=0
    while i<n:
        k=L[i]; i+=1
        if k<=6: w.put(k,3)
        else: w.put((1<<(k-3))-2,k-3)
        if i==special:
            while i<6 and L[i]==0: i+=1
            w.put((i-3)&3,2)
def rle_c(L):
    n=NC
    while n>0 and L[n-1]==0: n-=1
    out=[]; i=0
    while i<n:
        k=L[i]; i+=1
        if k==0:
            c=1
            while i<n and L[i]==0: i+=1; c+=1
            if c<=2: out+=[(0,0,0)]*c
            elif c<=18: out.append((1,c-3,4))
            elif c==19: out+=[(0,0,0),(1,15,4)]
            else: out.append((2,c-20,9))
        else: out.append((k+2,0,0))
    return n,out
def pslot(d): return d.bit_length()
def parse(data,cc,pc):
    """cc: cost per char/len symbol, pc: cost per distance slot -> list of (sym) or (sym,dist)"""
    n=len(data); INF=1e18; cost=[INF]*(n+1); cost[0]=0; frm=[None]*(n+1)
    for i in range(n):
        ci=cost[i]; c=ci+cc[data[i]]
        if c<cost[i+1]: cost[i+1]=c; frm[i+1]=(1,0)
        for ln_max,dist,ln_min in MT[i]:
            p=pslot(dist); b=ci+pc[p]
            for ln in range(ln_min,ln_max+1):
                c=b+cc[253+ln]
                if c<cost[i+ln]: cost[i+ln]=c; frm[i+ln]=(ln,dist)
    out=[]; i=n
    while i: ln,d=frm[i]; out.append((data[i-1],) if ln==1 else (253+ln,d)); i-=ln
    return out[::-1]
def matches(data):
    """for each position, the nearest distance for every achievable length"""
    n=len(data); last={}; prev=[-1]*n; res=[]
    for i in range(n):
        r=[]; best=2
        if i+3<=n:
            k=data[i:i+3]; j=last.get(k,-1)
            while j>=0 and i-j<=8192:
                m=min(256,n-i)
                if best<m and data[j+best]==data[i+best] or best==2:
                    l=0
                    while l<m and data[j+l]==data[i+l]: l+=1
                    if l>best: r.append((l,i-j-1,best+1)); best=l
                    if best>=m: break
                j=prev[j]
            prev[i]=last.get(k,-1); last[k]=i
        res.append(r)
    return res
import math
def emit(w,toks):
    cf=Counter(t[0] for t in toks); pf=Counter(pslot(t[1]) for t in toks if len(t)>1)
    CL,cc=lens_of(cf,NC); PL,pcst=lens_of(pf,NP)
    w.put(len(toks),16)
    if CL is None: w.put(0,5); w.put(0,5); w.put(0,9); w.put(cc,9)
    else:
        n,r=rle_c(CL); tf=Counter(x[0] for x in r); TL,tc=lens_of(tf,NT)
        put_pt(w,TL,tc,NT,5,3); T=codes(TL) if TL else None
        w.put(n,9)
        for s,v,k in r:
            if T: w.put(*T[s])
            if k: w.put(v,k)
    put_pt(w,PL,pcst,NP,4,-1)
    C=codes(CL) if CL else None; P=codes(PL) if PL else None
    for t in toks:
        if C: w.put(*C[t[0]])
        if len(t)>1:
            p=pslot(t[1])
            if P: w.put(*P[p])
            if p>1: w.put(t[1]-(1<<(p-1)),p-1)
def costs(toks):
    cf=Counter(t[0] for t in toks); pf=Counter(pslot(t[1]) for t in toks if len(t)>1); a=sum(cf.values()); b=max(1,sum(pf.values()))
    cc=[min(15,-math.log2(cf[i]/a)) if cf[i] else 14 for i in range(NC)]
    pc=[(min(13,-math.log2(pf[i]/b)) if pf[i] else 11)+max(0,i-1) for i in range(NP)]
    return cc,pc
def encode(data,nblk=1,iters=8):
    global MT
    MT=matches(data); cc=[8]*256+[8]*254; pc=[4+max(0,i-1) for i in range(NP)]; best=None
    for _ in range(iters):
        toks=parse(data,cc,pc)
        for nb in ([nblk] if nblk else (1,2,3,4,5,6)):
            w=W(); k=(len(toks)+nb-1)//nb
            for a in range(0,len(toks),k): emit(w,toks[a:a+k])
            o=w.done()
            if best is None or len(o)<len(best): best=o
        cc,pc=costs(toks)
    return best
