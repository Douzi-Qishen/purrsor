"""Create standard Win32 .res entries using the Python standard library."""
from pathlib import Path
from struct import pack,unpack_from
def aligned(b): return b + b'\0'*(-len(b)%4)
def resource(kind,number,payload):
    return pack("<IIHHHHIHHII",len(payload),32,65535,kind,65535,number,0,0x30 if kind else 0,0,0,0)+aligned(payload)
def wide(s):return (s+'\0').encode('utf-16le')
def block(key,data=b'',children=b'',text=False):
    b=aligned(pack('<HHH',0,len(data)//(2 if text else 1),int(text))+wide(key))+aligned(data)+children
    return pack('<H',len(b))+b[2:]
def version():
    fixed=pack('<13I',0xFEEF04BD,65536,65539,65540,65539,65540,63,0,0x40004,1,0,0,0)
    meta=dict(ProductName='Purrsor for Windows',FileDescription='Purrsor · Windows community port',FileVersion='1.3.1.4',ProductVersion='1.3.1.4',OriginalFilename='Purrsor.exe',LegalCopyright='CatKit © 2026 Leolty · Windows port © 2026 Douzi-Qishen · MIT')
    strings=b''.join(block(k,wide(v),text=True) for k,v in meta.items())
    return block('VS_VERSION_INFO',fixed,block('StringFileInfo',children=block('040904B0',children=strings,text=True),text=True)+block('VarFileInfo',children=block('Translation',pack('<HH',1033,1200)),text=True))
with Path('build/pet.res').open('wb') as f:
    f.write(resource(0,0,b''))
    icon=Path('assets/purrsor.ico').read_bytes()
    group=icon[:6]
    for i in range(unpack_from('<H',icon,4)[0]):
        at=6+i*16
        n,pos=unpack_from('<II',icon,at+8)
        group+=icon[at:at+12]+pack('<H',i+1)
        f.write(resource(3,i+1,icon[pos:pos+n]))
    f.write(resource(14,1,group))
    f.write(resource(16,1,version()))
    f.write(resource(24,1,Path('src/app.manifest').read_bytes()))
    for i,path in enumerate(['assets/cats.dat','assets/meow.wav','assets/purr-soft.wav','LICENSE','assets/rig.dat'],101):
        f.write(resource(10,i,Path(path).read_bytes()))
