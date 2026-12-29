#!/usr/bin/env python3
"""esp-mc 几何负载实验。只计数，不测帧率。Python 3.9+，无第三方依赖。"""
import math
from collections import defaultdict, Counter
from random import Random

SIZE = (80, 64, 80)
EYE = (40.5, 30.65, 40.5)
DEPTH = 32
SLOPE = math.tan(math.radians(32))
SIDE = 16

def scene(kind):
    """全局坐标 (x,y,z)，y 向上。0 空气，其他值是完全不透明的材质。"""
    nx, ny, nz = SIZE
    w = [[bytearray(ny) for _ in range(nz)] for _ in range(nx)]
    for x in range(nx):
        for z in range(nz):
            c = w[x][z]
            h = 29
            if kind == 'ridge':
                h += round(4*math.sin((x-40)*.22) + 3*math.sin((z-40)*.33))
            c[:h] = bytes([1])*h
            if kind == 'cave':
                lo = 27 + round(math.sin(x*.65)*math.cos(z*.33))
                hi = 34 + round(1.8*math.sin(x*.4)*math.cos(z*.42))
                c[:] = bytes([1])*ny
                if abs(x - 40 - 3*math.sin((z-40)*.36)) < 6:
                    c[lo:hi] = bytes(hi-lo)
    if kind == 'grove':
        r = Random(71)
        for a in range(4,76,7):
            for b in range(4,76,7):
                x,z = a+r.randrange(-1,2), b+r.randrange(-1,2)
                if (x-40)**2+(z-40)**2 < 25:
                    continue
                h = r.randrange(33,37)
                for u in range(-2,3):
                    for v in range(-2,3):
                        if abs(u)+abs(v) <= 3:
                            w[x+u][z+v][h-1:h+2]=bytes([3])*3
                w[x][z][29:h]=bytes([2])*(h-29)
    assert not w[40][40][30]
    return w

def rects(mask):
    """同一分区、材质、法向和平面的单位面，先扩宽再扩高。"""
    for i,j in sorted(mask):
        if (i,j) not in mask:
            continue
        end=i+1
        while (end,j) in mask:
            end+=1
        top=j+1
        while all((k,top) in mask for k in range(i,end)):
            top+=1
        for k in range(i,end):
            for q in range(j,top):
                mask.remove((k,q))
        yield i,j,end,top

def geometry(w):
    masks=defaultdict(set)
    # 每一内部边界只看一次。忽略常驻区以外的外壳。
    for x in range(SIZE[0]):
        for z in range(SIZE[2]):
            c=w[x][z]
            for y,m in enumerate(c):
                n=(w[x+1][z][y] if x+1<SIZE[0] else m,
                   c[y+1] if y+1<SIZE[1] else m,
                   w[x][z+1][y] if z+1<SIZE[2] else m)
                for axis,t in enumerate(n):
                    if bool(m)==bool(t):
                        continue
                    base=[x,y,z]
                    if not m:
                        base[axis]+=1
                    a,b=(axis+1)%3,(axis+2)%3
                    cell=tuple(q//SIDE for q in base)
                    masks[cell,axis,1 if m else -1,base[axis]+int(bool(m)),m or t].add((base[a],base[b]))
    raw=sum(map(len,masks.values()))
    parts=Counter()
    area=0
    visible={120:0,160:0}
    for (cell,axis,sign,d,_),mask in masks.items():
        a,b=(axis+1)%3,(axis+2)%3
        for i,j,end,top in rects(mask):
            area+=(end-i)*(top-j)
            parts[cell]+=1
            if sign*(EYE[axis]-d)<=0:
                continue
            lo=[d,d,d]
            hi=lo.copy()
            lo[a],lo[b],hi[a],hi[b]=i,j,end,top
            far=min(DEPTH,hi[2]-EYE[2])
            if far<=0 or lo[2]-EYE[2]>DEPTH:
                continue
            for width in visible:
                if all(lo[k]-EYE[k]<=far*scale and hi[k]-EYE[k]>=-far*scale
                       for k,scale in enumerate((SLOPE*width/120,SLOPE))):
                    visible[width]+=1
    assert raw==area and not any(masks.values())
    return raw,sum(parts.values()),max(parts.values()),visible

def rays(w,width):
    """每像素独立 DDA，不跳空区。眼睛格计一次，等距时按 x、y、z 先后过界。"""
    total=hits=0
    for v in range(120):
        for u in range(width):
            dx=(u+.5-width/2)*SLOPE/60
            dy=(59.5-v)*SLOPE/60
            sx=1 if dx>0 else -1
            sy=1 if dy>0 else -1
            ax,ay=abs(1/dx),abs(1/dy)
            x,y,z=map(int,EYE)
            tx=(x+int(sx>0)-EYE[0])/dx
            ty=(y+int(sy>0)-EYE[1])/dy
            tz=z+1-EYE[2]
            while True:
                total+=1
                if w[x][z][y]:
                    hits+=1
                    break
                if min(tx,ty,tz)>DEPTH:
                    break
                if tx<=ty and tx<=tz:
                    x+=sx
                    tx+=ax
                elif ty<=tz:
                    y+=sy
                    ty+=ay
                else:
                    z+=1
                    tz+=1
    return total,hits

def self_test():
    # 用已知面积、面数检查跨分区接缝和材质边界。
    w=[[bytearray(SIZE[1]) for _ in range(SIZE[2])] for _ in range(SIZE[0])]
    for x in (15,16):
        w[x][14][17]=1
    assert geometry(w)[:2]==(10,10)
    w[15][14][17]=0
    w[17][14][17]=1
    assert geometry(w)[:2]==(10,6)
    w[17][14][17]=2
    assert geometry(w)[:2]==(10,10)
    w[16][14][17]=w[17][14][17]=0
    for x in range(16,32):
        for y in range(16,32):
            for z in range(16,32):
                w[x][z][y]=(x+y+z)%2
    assert geometry(w)[:3]==(12288,12288,12288)

def main():
    self_test()
    print("screen,bytes,ms80,ms40,ms_left_serial_25hz_80,ms_left_serial_25hz_40")
    for px in [240,320]:
        size=px*240*2
        print(f"{px}x240,{size},{size/10000:.2f},{size/5000:.2f},{40-size/10000:.2f},{40-size/5000:.2f}")
    print("scene,unit_faces,quads,peak_quads_per_section,width,frustum_quads,dda_reads,hits")
    for k in ('flat','ridge','grove','cave'):
        w=scene(k)
        raw,merged,peak,views=geometry(w)
        if k=='flat':
            assert (raw,merged,peak)==(6400,25,1)
        for width,count in views.items():
            reads,hits=rays(w,width)
            if k=='flat':
                assert hits==width*55
            print(k,raw,merged,peak,width,count,reads,hits,sep=',')
    # 隔离的三维棋盘格，外部空气。每个实心格均有六个不相邻的面。
    assert sum(6 for x in range(16) for y in range(16) for z in range(16) if (x+y+z)%2)==12288

if __name__ == '__main__':
    main()
