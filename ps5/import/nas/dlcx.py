import zipfile,os,shutil,sys
z,out=sys.argv[1:3]; os.makedirs(out,exist_ok=True); n=0
for i in zipfile.ZipFile(z).infolist():
    if i.is_dir(): continue
    name=os.path.basename(i.filename)
    with zipfile.ZipFile(z).open(i) as f:
        h=f.read(4)
        if h not in (b'LIVE',b'PIRS',b'CON '): continue
        p=os.path.join(out,name)
        if os.path.exists(p) and os.path.getsize(p)==i.file_size: n+=1; continue
        with open(p,'wb') as o: o.write(h); shutil.copyfileobj(f,o,1<<22)
    n+=1
print(z.split('/')[-1],n,'packages')
