"""Read the fixed GP-50 LVGL font objects, including both locale tables.
All offsets and all alignments come from the verified Z image. Patches
are restricted to the uncompressed pixel streams of those objects."""
from dataclasses import dataclass
from struct import unpack,pack
import collections,re
import fonts as F
from fonts import sha
B=0x10000
LOCALES=(0x20003ed8,0x20003be4)
REGULAR=(0x130798,0x130d08,0x1313a4,0x131614,0x132094,0x132a04,0x133370,0x1343c4)
OTHER=(0x12dc30,0x12e2d0)+REGULAR[2:]
DEFAULT=0x13e84c
OBJECTS=tuple(sorted(set(REGULAR+OTHER+(DEFAULT,))))
@dataclass
class Char:
    cp:int
    addr:int
    stride:int
    advance:int
    w:int
    h:int
    x:int
    y:int
    grid:list

def data(b,a,n):
    assert B<=a<=B+len(b)-n,(hex(a),n)
    return b[a-B:a-B+n]

def pack_pixels(old,grid,bpp):
    # LVGL uses high bit first, tightly packed vertically across row breaks.
    raw=bytearray(old);mask=(1<<bpp)-1
    for k,v in enumerate(v for row in grid for v in row):
        i,r=divmod(k*bpp,8);r=8-bpp-r
        assert 0<=v<=mask
        raw[i]=(raw[i]&~(mask<<r))|(v<<r)
    return bytes(raw)

class Face:
    def __init__(self,b,p):
        self.address=p
        def block(a,n):return data(b,a,n)
        def u32(a):return int.from_bytes(block(a,4),'little')
        assert p in OBJECTS
        assert block(p,8)==pack('<II',0x39b68,0x39b36)
        self.height,self.baseline=unpack('<hh',block(p+8,4))
        d=u32(p+16)
        bitmap,metrics,cmap,kern,meta=unpack('<5I',block(d,20))
        self.start=bitmap
        self.bpp=bpp=(meta>>25)&15
        self.kern=kern
        nmap=(meta>>16)&511
        assert bpp==(4 if p==DEFAULT else 2) and (meta>>30)==0
        assert nmap in (1,2) and bool(kern)==(p==DEFAULT)
        codes={}
        for j in range(nmap):
            start,length,index,sparse,offset,count,kind=unpack('<IHHIIHH',block(cmap+20*j,20))
            assert kind in (2,3) and not offset
            if kind==2:
                assert not sparse and not count
                ids=range(length)
            else:
                assert sparse and count
                ids=list(unpack('<%dH'%count,block(sparse,2*count)))
                assert ids==sorted(set(ids)) and ids[-1]<length
            for k,cp in enumerate(ids):
                assert index+k not in codes
                codes[index+k]=start+cp
        assert sorted(codes)==list(range(1,len(codes)+1))
        assert metrics+8*(len(codes)+1)==bitmap
        cursor=bitmap
        self.chars={}
        self.top=(1<<bpp)-1
        for k in sorted(codes):
            cp=codes[k];assert cp not in self.chars
            code,w,h,x,y=unpack('<IBBbb',block(metrics+8*k,8))
            a=bitmap+(code&1048575)
            assert cursor==a and (code>>20)>0,(p,k)
            n=(bpp*w*h+7)//8;stream=block(a,n)
            vals=[(stream[t*bpp//8]>>(8-bpp-t*bpp%8))&self.top for t in range(w*h)]
            grid=[vals[j*w:j*w+w] for j in range(h)]
            assert pack_pixels(stream,grid,bpp)==stream
            self.chars[cp]=Char(cp,a,n,code>>20,w,h,x,y,grid)
            cursor=a+n
        self.end=cursor
        assert cursor<=next((a for a in OBJECTS if a>p),0x14066c)

def table(b):
    found=tuple(B+m.start() for m in re.finditer(re.escape(pack('<II',0x39b68,0x39b36)),b))
    assert found==OBJECTS
    def ram(a,n):return data(b,a-0x20003900+0x16b540,n)
    for j,t in enumerate(LOCALES):
        assert int.from_bytes(ram(0x2000390c+12*j,4),'little')==t
        assert unpack('<8I',ram(t,32))==(REGULAR,OTHER)[j]
    # Two sethi / ori pairs reference the widget default directly.
    for pc, rt in ((0x2f484,0), (0x30b04,1)):
        hi,lo=unpack('>II',data(b,pc,8))
        assert hi>>25==0x23 and lo>>25==0x2c
        assert (hi>>20)&31==rt and (lo>>20)&31==rt and (lo>>15)&31==rt
        assert ((hi & 0xfffff)<<12 | (lo & 0x7fff))==DEFAULT
    return [Face(b,p) for p in found]

def apply(b):
    result=bytearray(b)
    report=[];regions=[]
    for i,f in enumerate(table(b)):
        tally=collections.Counter()
        changed=[];protected=0
        for cp,ch in f.chars.items():
            grid=ch.grid
            old=data(b,ch.addr,ch.stride)
            if f.address==DEFAULT and cp not in F.LATIN:
                protected+=1
                continue
            if i<4:
                assert all(v in (0,3) for r in grid for v in r)
                new=F.light([[int(bool(v)) for v in r] for r in grid],thin=cp>255)
            else:
                new=F.gentle(grid,f.top)
            assert len(new)==ch.h and all(len(row)==ch.w for row in new)
            for r,s in zip(grid,new):
                for u,v in zip(r,s):
                    assert (u>f.top//2)==(v>f.top//2)
                    if u!=v:tally[(u,v)]+=1
            stream=pack_pixels(old,new,f.bpp)
            assert len(stream)==ch.stride
            if stream!=old:
                a=ch.addr-B
                result[a:a+len(stream)]=stream
                changed.append(cp)
        before=data(b,f.start,f.end-f.start)
        after=data(result,f.start,f.end-f.start)
        regions.append(('LVGL%02d'%i,f.start,f.end))
        report.append(dict(address=hex(f.address),height=f.height,baseline=f.baseline,bpp=f.bpp,
            pixels=[hex(f.start),hex(f.end)],characters=len(f.chars),changed=len(changed),
            changed_ascii=sum(k<127 for k in changed),protected=protected,
            sample=''.join(chr(k) for k in changed if k<127),
            edits={'%d->%d'%k:v for k,v in sorted(tally.items())},
            bytes_changed=sum(u!=v for u,v in zip(before,after)),pixels_changed=sum(tally.values()),
            original_sha256=sha(before),new_sha256=sha(after)))
    for f1,f2 in zip(table(b),table(result)):
        assert f1.chars.keys()==f2.chars.keys()
        for k,g in f1.chars.items():
            h=f2.chars[k]
            assert vars(g)|dict(grid=[])==vars(h)|dict(grid=[])
            for r,s in zip(g.grid,h.grid):
                assert [a>f1.top//2 for a in r]==[a>f2.top//2 for a in s]
            if f1.address==DEFAULT and k not in F.LATIN:assert g==h
    return bytes(result),report,regions
