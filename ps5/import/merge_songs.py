#!/usr/bin/env python3
"""merge_songs.py <console folder> <disc folder> <out>: library.txt and ids.txt of the console with the disc's songs added."""
import re,sys
def lib(p):
    s=open(p,encoding='utf-8',newline='').read(); i=s.index('[song]'); return s[:i],['[song]'+x for x in s[i:].split('[song]')[1:]]
import os
h,a=lib(sys.argv[1]+'/library.txt'); _,b=lib(sys.argv[2]+'/library.txt'); g=lambda x,k:(re.search(r'^'+k+r'=(.*?)\r?$',x,re.M) or [0,''])[1]
crlf='\r\n' in h or '\r\n' in a[0]
have={g(x,'id') for x in a}; b=[x for x in b if g(x,'id') not in have]
assert all(g(x,'source')=='gh3' for x in b)
os.makedirs(sys.argv[3],exist_ok=True)
open(sys.argv[3]+'/library.txt','w',encoding='utf-8',newline='').write(h+''.join(x if x.endswith('\n\n') or x.endswith('\r\n\r\n') else x.rstrip('\r\n')+'\n\n' for x in a+b))
i=open(sys.argv[1]+'/ids.txt',encoding='utf-8').read(); j=open(sys.argv[2]+'/ids.txt',encoding='utf-8').read(); rows=i.splitlines(); rows+=[r for r in j.splitlines() if r not in rows]
open(sys.argv[3]+'/ids.txt','w',encoding='utf-8').write('\n'.join(rows)+'\n')
print(len(a),'+',len(b),'songs, crlf',crlf,'ids',len(rows))
