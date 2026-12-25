"""PBx font compiler. Offline coverage from the existing PBx 5x7 grid and
in-place tonal refinement of decoded GP-50 LVGL glyphs. No imported fonts."""
from pathlib import Path
import re,struct,hashlib,collections
ROOT=Path(__file__).resolve().parents[2]
LATIN=range(32,127)
PBX=0x1a77d4
def sha(b):return hashlib.sha256(b).hexdigest()
def grid(rows,width=5):
    if width==4:
        return [[int(bool(r&b)) for b in (16,12,2,1)] for r in rows]
    return [[(r>>(4-i))&1 for i in range(5)] for r in rows]
def get(g,x,y):return g[y][x] if 0<=y<len(g) and 0<=x<len(g[y]) else 0
DIR=((-1,-1),(1,-1),(-1,1),(1,1))
def light(g,peak=3,thin=False):
    """Keep a one-pixel core. Ink only beside diagonal contacts or at
    an exposed L corner. No spreading into counters one pixel wide."""
    h=len(g);w=len(g[0]) if g else 0
    dest=[list(row) for row in g]
    if h<3 or w<2:return [[peak*v for v in row] for row in g]
    for y,row in enumerate(g):
        for x,value in enumerate(row):
            a=get(g,x-1,y);b=get(g,x+1,y)
            c=get(g,x,y-1);d=get(g,x,y+1)
            if not value and (a+b)==1 and (c+d)==1:
                # Only the middle of an otherwise empty 2x2 diagonal.
                sx=b-a;sy=d-c
                if not get(g,x+sx,y+sy):
                    dest[y][x]=1
            if value and not thin and (a+b)==1 and (c+d)==1:
                sx=b-a;sy=d-c
                if get(g,x+2*sx,y) and get(g,x,y+2*sy) and not get(g,x+sx,y+sy):
                    dest[y][x]=peak-1
                else:dest[y][x]=peak
            elif value:dest[y][x]=peak
    return dest

def contours(g):
    """Trace the centerline of a large PBx character. Join a diagonal
    only when neither of its two orthogonal neighbors already joins it.
    Use a short quadratic on rounded elbows. Straight stems keep their
    full two physical pixels. This computation exists only on the Mac."""
    nodes={(x,y) for y,row in enumerate(g) for x,v in enumerate(row) if v}
    def center(p):return (2*p[0]+1,2*p[1]+1)
    lines=[]
    def mid(p,q):return ((p[0]+q[0])/2,(p[1]+q[1])/2)
    for x,y in sorted(nodes):
        p=center((x,y));adj=[]
        for dx,dy in ((0,-1),(1,0),(0,1),(-1,0),*DIR):
            if (x+dx,y+dy) not in nodes:continue
            if dx and dy and ((x+dx,y) in nodes or (x,y+dy) in nodes):continue
            adj.append(mid(p,center((x+dx,y+dy))))
        if len(adj)==2:
            a,b=adj;old=a
            for j in range(1,5):
                t=j/4
                q=tuple((1-t)**2*a[i]+2*t*(1-t)*p[i]+t*t*b[i] for i in (0,1))
                lines.append((old,q));old=q
        elif adj:lines.extend((p,q) for q in adj)
        else:lines.append((p,p))
    return lines

def large(g):
    # Deterministic eight-by-eight subpixel coverage. The firmware never
    # interpolates a frame, allocates a surface or follows a contour.
    N=8
    cells=[0]*(14*10)
    for (x,y),(u,v) in contours(g):
        dx=u-x;dy=v-y;den=dx*dx+dy*dy
        for j in range(max(0,int((min(y,v)-1)*N)),min(14*N,int((max(y,v)+1)*N))):
            b=(j+.5)/N-y
            for i in range(max(0,int((min(x,u)-1)*N)),min(10*N,int((max(x,u)+1)*N))):
                a=(i+.5)/N-x
                t=min(1,max(0,(dx*a+dy*b)/den)) if den else 0
                if (a-dx*t)**2+(b-dy*t)**2<=1:
                    cells[j//N*10+i//N]|=1<<((j%N)*N+i%N)
    def quantize(count):
        return 0 if count<=7 else 1 if count<=31 else 2 if count<=56 else 3
    return [[quantize(cells[j*10+i].bit_count()) for i in range(10)] for j in range(14)]

def gentle(g,top):
    """Already antialiased LVGL. Touch only hard square elbows on broad
    strokes. Keep the threshold silhouette, weak coverage and hairlines."""
    dest=[list(row) for row in g]
    if not g or len(g)<5 or len(g[0])<4:return dest
    dim=1 if top==3 else 3
    for y,row in enumerate(g):
        for x,val in enumerate(row):
            if val not in (0,top):continue
            for dx,dy in DIR:
                def at(i,j):return get(g,x+dx*i,y+dy*j)
                if min(at(0,1),at(1,0),at(1,1))!=top:continue
                if max(at(-1,0),at(0,-1),at(-1,-1)):continue
                if val==top:
                    if min(at(0,2),at(2,0))<top:continue
                    dest[y][x]=top-dim
                else:
                    if not 0<x<len(row)-1 or not 0<y<len(g)-1:continue
                    if min(at(1,-1),at(-1,1))<top:continue
                    dest[y][x]=dim
                break
    return dest

def letters():
    raw=(ROOT/'pbx/platform/font.inc').read_text()
    rows=[list(map(int,a.split(','))) for a in re.findall(r'^\s+\{([0-9,]+)\},',raw,re.M)]
    assert len(rows)==95 and all(len(row)==7 and max(row)<32 for row in rows)
    return {chr(i):r for i,r in zip(LATIN,rows)}

def masks():
    letter=letters()
    small=bytearray()
    narrow=bytearray(20*7)
    big=bytearray()
    def packed(g):return sum(v<<(2*i) for i,v in enumerate([a for row in g for a in row]))
    for c,rows in letter.items():
        g=grid(rows)
        small.extend(packed(light(g)).to_bytes(9,'little'))
        if c in 'aster':
            i=(ord(c)-ord('a'))*7
            narrow[i:i+7]=packed(light(grid(rows,4))).to_bytes(7,'little')
        for row in large(g):
            big.extend(packed([row]).to_bytes(3,'little'))
    assert tuple(map(len,(small,narrow,big)))==(855,140,3990)
    return dict(soft_small=bytes(small),soft_narrow=bytes(narrow),soft_upper=bytes(big[:48*42]),soft_lower=bytes(big[48*42:]))
def host_data(path):
    text='#include "ink.h"\n'
    for name,values in masks().items():
        width={'soft_small':9,'soft_narrow':7,'soft_upper':42,'soft_lower':42}[name]
        text+='const uint8_t %s[%d][%d]={\n'%(name,len(values)//width,width)
        for j in range(0,len(values),width):text+='{'+','.join(map(str,values[j:j+width]))+'},\n'
        text+='};\n'
    path.write_text(text)
