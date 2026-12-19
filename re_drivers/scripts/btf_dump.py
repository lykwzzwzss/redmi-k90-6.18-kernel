#!/usr/bin/env python3
"""Minimal BTF dumper for kernel modules (ELF .BTF section)."""
import struct, sys
from elftools.elf.elffile import ELFFile

KIND = {0:'UNKN',1:'INT',2:'PTR',3:'ARRAY',4:'STRUCT',5:'UNION',6:'ENUM',7:'FWD',8:'TYPEDEF',9:'VOLATILE',10:'CONST',11:'RESTRICT',12:'FUNC',13:'FUNC_PROTO',14:'VAR',15:'DATASEC',16:'FLOAT',17:'DECL_TAG',18:'TYPE_TAG',19:'ENUM64'}

def parse(path):
    with open(path,'rb') as f:
        e=ELFFile(f)
        sec=e.get_section_by_name('.BTF')
        if sec is None: return None
        b=sec.data()
    magic,ver,flags,hdr_len,type_off,type_len,str_off,str_len=struct.unpack_from('<HBBIIIII',b,0)
    assert magic==0xeb9f, hex(magic)
    types=b[hdr_len+type_off:hdr_len+type_off+type_len]
    strs=b[hdr_len+str_off:hdr_len+str_off+str_len]
    def s(off):
        if off==0: return ''
        end=strs.find(b'\0',off)
        return strs[off:end].decode('utf-8','replace')
    recs=[None]  # 1-based
    p=0
    while p < len(types):
        name_off,info,size_type=struct.unpack_from('<III',types,p); p+=12
        vlen=info & 0xffff; kind=(info>>24)&0x1f; kflag=(info>>31)&1
        r={'id':len(recs),'name':s(name_off),'kind':kind,'vlen':vlen,'kflag':kflag,'size_type':size_type,'extra':[]}
        if kind==1:
            r['extra']=struct.unpack_from('<I',types,p); p+=4
        elif kind==3:
            r['extra']=struct.unpack_from('<III',types,p); p+=12
        elif kind in (4,5):
            r['extra']=[struct.unpack_from('<III',types,p+i*12) for i in range(vlen)]; p+=vlen*12
        elif kind==6:
            r['extra']=[struct.unpack_from('<Ii',types,p+i*8) for i in range(vlen)]; p+=vlen*8
        elif kind==13:
            r['extra']=[struct.unpack_from('<II',types,p+i*8) for i in range(vlen)]; p+=vlen*8
        elif kind==14:
            r['extra']=struct.unpack_from('<I',types,p); p+=4
        elif kind==15:
            r['extra']=[struct.unpack_from('<III',types,p+i*12) for i in range(vlen)]; p+=vlen*12
        elif kind==17:
            r['extra']=struct.unpack_from('<I',types,p); p+=4
        elif kind==19:
            r['extra']=[struct.unpack_from('<III',types,p+i*12) for i in range(vlen)]; p+=vlen*12
        recs.append(r)
    return recs,s

def tname(recs,tid,seen=None):
    if tid==0: return 'void'
    r=recs[tid]
    k=r['kind']; nm=r['name']
    if k==1: return nm or 'int'
    if k==2: return tname(recs,r['size_type'])+' *'
    if k==3:
        elem,idx,n=r['extra']
        return '%s[%d]'%(tname(recs,elem),n)
    if k in (4,5): return ('struct ' if k==4 else 'union ')+(nm or '{anon}')
    if k==6: return 'enum '+(nm or '{anon}')
    if k==7: return ('struct ' if r['kflag']==0 else 'union ')+(nm or '{anon}')
    if k in (8,9,10,11,18): return (nm if nm else '') or tname(recs,r['size_type']) if k!=8 else nm
    if k==16: return nm or 'float'
    if k==13: return 'func_proto'
    if k==12: return 'func '+nm
    if k==14: return nm
    return KIND.get(k,'?')+':'+nm

def main():
    path=sys.argv[1]
    out=sys.argv[2] if len(sys.argv)>2 else None
    res=parse(path)
    lines=[]
    if res is None:
        lines.append('NO BTF'); open(out,'w').write('\n'.join(lines)) if out else print(lines[0]); return
    recs,strs=res
    lines.append('== TYPES (%d) =='%(len(recs)-1))
    for r in recs[1:]:
        k=r['kind']
        if k in (4,5):
            lines.append('%s %s (id=%d size=%d vlen=%d%s):'%('struct' if k==4 else 'union', r['name'] or '{anon}', r['id'], r['size_type'], r['vlen'], ' kflag' if r['kflag'] else ''))
            for (no,ty,off) in r['extra']:
                bitoff=off & 0xffffff if r['kflag'] else off
                bitsz=off>>24 if r['kflag'] and (off>>24) else None
                lines.append('  +0x%03x%s %-28s %s'%(bitoff//8, (' bits=%d'%bitsz) if bitsz else '', tname(recs,ty), s(no)))
        elif k==13:
            lines.append('func_proto id=%d ret=%s args=%d:'%(r['id'], tname(recs,r['size_type']), r['vlen']))
            for (no,ty) in r['extra']:
                lines.append('    %s %s'%(tname(recs,ty), s(no)))
        elif k==12:
            lines.append('func id=%d name=%s type=%s linkage=%s'%(r['id'], r['name'], tname(recs,r['size_type']), r['vlen']))
        elif k==6:
            lines.append('enum %s vlen=%d:'%(r['name'],r['vlen']))
            for (no,val) in r['extra']:
                lines.append('    %s = %d'%(s(no), val))
        elif k==19:
            lines.append('enum64 %s vlen=%d:'%(r['name'],r['vlen']))
            for (no,lo,hi) in r['extra']:
                lines.append('    %s = %d'%(s(no), lo | (hi<<32)))
        elif k in (8,):
            lines.append('typedef id=%d %s = %s'%(r['id'], r['name'], tname(recs,r['size_type'])))
        elif k in (2,9,10,11,18):
            lines.append('%s id=%d -> %s (name=%s)'%(KIND[k], r['id'], tname(recs,r['size_type']), r['name']))
        elif k==14:
            lines.append('var id=%d %s type=%s'%(r['id'], r['name'], tname(recs,r['size_type'])))
        elif k==15:
            lines.append('datasec %s vlen=%d'%(r['name'],r['vlen']))
        elif k==1:
            lines.append('int id=%d %s size=%d'%(r['id'], r['name'], r['size_type']))
        elif k==3:
            lines.append('array id=%d %s'%(r['id'], tname(recs,r['id'])))
        else:
            lines.append('%s id=%d name=%s type=%d'%(KIND.get(k,'?'), r['id'], r['name'], r['size_type']))
    txt='\n'.join(lines)
    if out:
        open(out,'w').write(txt+'\n')
        print('wrote',out,len(txt),'chars, types',len(recs)-1)
    else:
        print(txt)

if __name__=='__main__':
    main()
