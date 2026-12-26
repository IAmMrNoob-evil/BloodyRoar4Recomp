"""Lists functions that are only reached through a pointer and have no entry in the recompiled table.
usage: find_entries.py ELF register_functions.cpp"""
import re,struct,sys
b=open(sys.argv[1],'rb').read()
phoff,=struct.unpack_from('<I',b,28); phn,=struct.unpack_from('<H',b,44); segs=[]
for i in range(phn):
    t,off,va,_,fs,ms,fl,_=struct.unpack_from('<8I',b,phoff+32*i)
    if t==1: segs.append((va,b[off:off+fs]))
src=open(sys.argv[2]).read()
reg={int(m,16) for m in re.findall(r'; // 0x([0-9a-f]+)',src)}
owner=dict((int(a,16),f) for f,a in re.findall(r'= (\w+); // 0x([0-9a-f]+)',src))
lo,hi=0x100008,0x2f9c0c
def word(a):
    for va,d in segs:
        if va<=a<va+len(d)-3: return struct.unpack_from('<I',d,a-va)[0]
def starts_function(a):
    p=a-4
    while word(p)==0 and p>a-64: p-=4
    # p is the delay slot, or the jump itself when the delay slot is a nop
    return any(word(q) is not None and (word(q)==0x03e00008 or word(q)>>26==2 or (word(q)>>16)==0x1000) for q in (p,p-4))
found={}
for va,d in segs:
    for o in range(0,len(d)-3,4):
        v,=struct.unpack_from('<I',d,o); a=va+o
        if not lo<=a<hi and lo<=v<hi and v%4==0: found.setdefault(v,[]).append('data %x'%a)
regs={}
for a in range(lo,hi,4):
    w=word(a); op=w>>26; rs=w>>21&31; rt=w>>16&31; imm=w&0xffff
    if op==15: regs[rt]=(imm<<16,a); continue
    if op in(9,13) and rs in regs and a-regs[rs][1]<=80:
        v=regs[rs][0]+(imm if op==13 else (imm^0x8000)-0x8000)
        if lo<=v<hi and v%4==0: found.setdefault(v,[]).append('code %x'%a)
miss=sorted(v for v in found if v not in reg)
good=[v for v in miss if starts_function(v)]
print(len(found),'pointers into code,',len(miss),'without an entry,',len(good),'look like function starts')
for v in good: print('%x'%v,'%08x'%word(v),found[v][:3])
print('others:'); 
for v in miss:
    if v not in good: print('%x'%v,'%08x'%word(v),found[v][:2])
