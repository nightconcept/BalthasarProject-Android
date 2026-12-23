# the cartridge's mirror against the draw list and the object records, on its own WRAM at a frame's end
import sys,glob,collections
T=collections.Counter(); ex=[]
for f in sorted(glob.glob(sys.argv[1]+'/*.wram')):
    r=open(f,'rb').read()
    if len(r)<0x20000: continue
    cur={0:[0x770,0x8A0,0x907],1:[0x8A0,0x900,0x91A],2:[0x710,0x770,0x901]}; obj=0;ent=0;bad=0;ref=0;hib=0;hid=0;xc=0;ov=0;rows=[]
    HI=[[0x4F00],[0x4F00,0x4F01],[0x4F00,0x4F01,0x4B40],[0x4F00,0x4F01,0x4B40,0x4B41,0x4F80,0x4F81]]
    for Y in range(0x7E,-1,-2):
        o=r[0xE00+Y]; g=0
        while not o&0x80 and g<128:
            g+=1; cls=r[0x1201+o]&3; n=r[0x1B00+o]; tt=cls+1
            if cls!=3 and not n&0x80 and (n&0x7F)<tt: ref+=1; o=r[0xE81+o]; continue
            p=r[0xF80+o]&0xC; k=0 if p==0 else 1 if p&4 else 2; ng=[1,2,3,6][cls]; base=r[0x1700+o]|r[0x1701+o]<<8
            obj+=1; m=cur[k][0]
            for e in range(4*ng):
                a=0x10000+((0x4BC0+base+8*e)&0xFFFF); want=(r[a],r[a+1],r[a+6],r[a+7]); got=tuple(r[m+4*e:m+4*e+4]); ent+=1; bad+=want!=got; hid+=want[1]>=0xE0 and want[1]<0xF1
            for q in range(ng):
                w=r[0x10000+((HI[cls][q]+o)&0xFFFF)]; h=r[cur[k][2]+q]; hib+=w!=h; xc+=bin(w&0x55).count('1')
            rows.append((o//2,'ABC'[k] if 0 else ('main','B','C')[k],Y,cls,(m-0x700)//4,4*ng))
            cur[k][0]+=16*ng; cur[k][2]+=ng; ov+=cur[k][0]>cur[k][1]; o=r[0xE81+o]
    loc=r[0x100]|r[0x101]<<8
    if obj==0 or obj>60 or loc>=0x1F0 or ref>60: T['not a field frame']+=1; continue
    T['states']+=1;T['objects']+=obj;T['entries']+=ent;T['main bytes differ (entries)']+=bad;T['high bytes differ']+=hib;T['refused']+=ref;T['clamped to E0']+=hid;T['X bit 8 set']+=xc;T['over capacity']+=ov
    loc=r[0x100]|r[0x101]<<8; ex.append((bad+hib,obj,ref,hid,xc,loc,f.split('/')[-1],rows))
print(dict(T))
for x in sorted(ex,key=lambda x:-x[0])[:int(sys.argv[2])]: print(x[:7])
for x in sorted(ex,key=lambda x:-x[1])[:3]: print(x[:7],x[7])
for x in sorted(ex,key=lambda x:-x[2])[:3]: print('refused',x[:7])
