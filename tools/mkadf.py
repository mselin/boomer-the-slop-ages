import struct, subprocess, sys
elf, boot, out = sys.argv[1:4]
d = open(elf,'rb').read()
# minimal ELF32 big-endian reader
shoff, = struct.unpack('>I', d[32:36]); shentsize, shnum, shstrndx = struct.unpack('>HHH', d[46:52])
secs=[]
for i in range(shnum):
    secs.append(struct.unpack('>IIIIIIIIII', d[shoff+i*shentsize:shoff+i*shentsize+40]))
strtab = secs[shstrndx]
def name(s): 
    o=strtab[4]+s[0]; return d[o:d.index(b'\0',o)].decode()
img=b''; bss=0; rel=[]
for s in secs:
    n=name(s)
    if n=='.text': img=d[s[4]:s[4]+s[5]]; assert s[3]==0
    if n=='.bss': bss=s[5]; assert s[3]==len(img)
    if s[1]==4:  # RELA
        for o in range(s[4], s[4]+s[5], 12):
            off, info, add = struct.unpack('>IIi', d[o:o+12])
            t = info & 0xff
            if t==1: rel.append(off)
            elif t in (4,5,6,0): pass     # pc-relative
            else: raise SystemExit('unsupported reloc %d'%t)
rel.sort()
table = b''.join(struct.pack('>I',r) for r in rel)
load = img+table
load += bytes(-len(load)%512)
total = max(len(load), len(img)+bss)
b = bytearray(open(boot,'rb').read())
# params are the last 16 bytes of the boot code
b[-16:] = struct.pack('>IIII', total, len(load), len(img), len(rel))
b += bytes(1024-len(b))
s=0
for i in range(0,1024,4):
    s += struct.unpack('>I', b[i:i+4])[0]
    if s>0xffffffff: s=(s&0xffffffff)+1
b[4:8]=struct.pack('>I', (~s)&0xffffffff)
adf = bytes(b)+load
assert len(adf)<=901120
open(out,'wb').write(adf+bytes(901120-len(adf)))
print('image %d bytes, bss %d, %d relocs, alloc %d'%(len(img),bss,len(rel),total))
