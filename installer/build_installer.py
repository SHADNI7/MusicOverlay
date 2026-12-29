from pathlib import Path
import hashlib,zipfile,subprocess,sys,struct
root=Path(__file__).resolve().parent
payload=Path(sys.argv[1]).resolve();out=Path(sys.argv[2]).resolve()
assert out.is_relative_to(root.resolve()) and not out.exists(),out
assert payload.is_relative_to(root.resolve()) or payload.is_relative_to(root.parent.resolve())
assert payload.is_dir()
out.mkdir(parents=True)
files=sorted(p for p in payload.rglob("*") if p.is_file())
rels={p.relative_to(payload).as_posix():p for p in files}
assert len(rels)==len({n.lower() for n in rels}) and all(not p.is_symlink() for p in files)
required={"music-overlay-native.dll","data/app/server.cjs","data/runtime/node.exe"}
assert required.issubset(rels)
fixture=len(sys.argv)==4 and sys.argv[3]=="--fixture"
assert len(sys.argv)==(4 if fixture else 3)
if fixture:
 assert payload.is_relative_to((root/"qa").resolve()) and out.is_relative_to((root/"qa").resolve())
else:
 def pe(p):
  with p.open("rb") as f:
   assert f.read(2)==b"MZ"
   f.seek(0x3c);off=struct.unpack("<I",f.read(4))[0];f.seek(off);assert f.read(4)==b"PE\0\0"
   machine,sections,stamp,symbols,nsymbols,optional,flags=struct.unpack("<HHIIIHH",f.read(20));assert machine==0x8664
   return flags
 assert pe(rels["music-overlay-native.dll"])&0x2000
 assert not (pe(rels["data/runtime/node.exe"])&0x2000)
 with rels["data/runtime/node.exe"].open("rb") as f:assert hashlib.file_digest(f,"sha256").hexdigest()=="48d1892809ac34d21aed7b21b3fbf6d6a4273b34a6637215e02f2d8fcefcb38e"
 assert b"4.2.16" in rels["data/app/server.cjs"].read_bytes() and b"nativeOwner" in rels["data/app/server.cjs"].read_bytes()
manifest=out/"payload.tsv";archive=out/"payload.zip"
sha=lambda p: hashlib.file_digest(p.open("rb"),"sha256").hexdigest()
manifest.write_text("MusicOverlayOBS/4.2.16/33.0.3/windows-x64\n"+"".join(f"{sha(p)}\t{p.stat().st_size}\t{n}\n" for n,p in rels.items()),encoding="utf-8",newline="\n")
with zipfile.ZipFile(archive,"x",compression=zipfile.ZIP_DEFLATED,compresslevel=5) as z:
 for n,p in rels.items():z.write(p,n)
with zipfile.ZipFile(archive) as z:
 assert z.testzip() is None and set(z.namelist())==set(rels)
 for n,p in rels.items():
  with z.open(n) as f:assert hashlib.file_digest(f,"sha256").hexdigest()==sha(p)
csc=Path(r"C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe")
exe=out/"MusicOverlay-4.2.16-Setup.exe"
cmd=[str(csc),"/nologo","/utf8output","/target:winexe","/platform:x64","/optimize+","/out:"+str(exe),"/win32manifest:"+str(root/"src/installer.manifest"),"/win32icon:"+str(root/"src/MusicOverlay.ico"),"/resource:"+str(root/"src/MusicOverlay.ico")+",MusicOverlay.AppIcon","/resource:"+str(root/"src/MusicOverlay-icon.png")+",MusicOverlay.LogoPng","/r:System.IO.Compression.dll","/r:System.IO.Compression.FileSystem.dll","/r:System.Drawing.dll","/r:System.Windows.Forms.dll","/resource:"+str(archive)+",MusicOverlay.PayloadZip","/resource:"+str(manifest)+",MusicOverlay.PayloadManifest","/resource:"+str(root/"previous-manifest.tsv")+",MusicOverlay.PreviousManifest",str(root/"src/InstallerCore.cs"),str(root/"src/SceneCleanup.cs"),str(root/"src/InstallerUI.cs")]
subprocess.run(cmd,check=True)
print("SETUP",str(exe),exe.stat().st_size,sha(exe),"payload",len(files),sha(manifest),sha(archive),flush=True)
