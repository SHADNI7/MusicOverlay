from pathlib import Path
import subprocess,shutil,hashlib,os,json,uuid,sys
r=Path(__file__).resolve().parents[1];qa=r/"qa";qa.mkdir(exist_ok=True)
old=Path(sys.argv[1]).resolve();new=Path(sys.argv[2]).resolve();ref=Path(sys.argv[3]).resolve()
old_manifest=Path(sys.argv[4]).resolve();new_manifest=new.parent/"payload.tsv";old_payload=Path(sys.argv[5]).resolve()
d=qa/("upgrade-"+uuid.uuid4().hex[:8]);d.mkdir();obs=d/"OBS";bin=obs/"bin/64bit";bin.mkdir(parents=True)
for n in ["obs64.exe","obs.dll"]:shutil.copyfile(ref/"bin/64bit"/n,bin/n)
(obs/"portable_mode").write_bytes(b"");(obs/"plugins/unrelated").mkdir(parents=True);(obs/"plugins/unrelated/other.txt").write_text("unrelated")
(obs/"config").mkdir();(obs/"config/scene.json").write_text("existing QA scene")
local=d/"local";data=local/"MusicOverlay4";data.mkdir(parents=True);(data/"state.json").write_text('{"queue":[{"id":"test"}],"settings":{"theme":"newyear"}}')
(data/"protected.bin").write_bytes(b"synthetic credential marker, not actual token")
plug=obs/"plugins/music-overlay-native";env=os.environ.copy();env.update(LOCALAPPDATA=str(local),APPDATA=str(d/"roaming"),MUSICOVERLAY_DATA=str(data))
results=[]
def check(ok,label):
 results.append((label,bool(ok)));assert ok,label
def sha(p):
 with p.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()
def snapshot():
 return {str(p.relative_to(d)):sha(p) for root in (obs/"config",obs/"plugins/unrelated",data) for p in root.rglob("*") if p.is_file()}
before=snapshot()
def run(exe,action,expected=0):
 p=subprocess.run([str(exe),"--"+action,"--obs",str(obs),"--portable"],env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=60,creationflags=subprocess.CREATE_NO_WINDOW)
 check(p.returncode==expected,exe.name+" "+action+" exit "+str(p.returncode)+" expected "+str(expected))
 return p
def verify(manifest):
 check((plug/".music-overlay-install.tsv").read_bytes()==manifest.read_bytes(),"ownership exact")
 expected={".music-overlay-install.tsv"}
 for line in manifest.read_text(encoding="utf-8").splitlines()[1:]:
  if not line:continue
  h,n,path=line.split("\t");p=plug/path;check(p.stat().st_size==int(n) and sha(p)==h,"exact "+path);expected.add(path)
 check({p.relative_to(plug).as_posix() for p in plug.rglob("*") if p.is_file()}==expected,"no obsolete/extra installed files")
# Seed the exact previous installation from the verified release payload, not the live user install.
# This permits isolated upgrade QA even while unrelated normal OBS is running.
def seed_old():
 assert not plug.exists();plug.mkdir()
 assert sha(old_manifest)=="5f0e5aa62b06a86624b8d8b10d0c2beedba2c070361f08e8401fccea269abcda"
 assert sha(old)=="38681f2405c311f603acf2ab546ae208eaae64bb7b48ecd888d5e035ca778822"
 for line in old_manifest.read_text(encoding="utf-8").splitlines()[1:]:
  if not line:continue
  h,n,path=line.split("\t");src=old_payload/path;dst=plug/path
  assert src.stat().st_size==int(n) and sha(src)==h
  dst.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(src,dst);assert sha(dst)==h
 shutil.copyfile(old_manifest,plug/".music-overlay-install.tsv")
# Upgrade exact previous and verify old files removed or replaced; preserve unrelated state.
seed_old();verify(old_manifest);check(before==snapshot(),"old install preserves data")
owned=subprocess.Popen([str(plug/"data/runtime/node.exe"),"-e","setTimeout(()=>{},120000)"],env=env,creationflags=subprocess.CREATE_NO_WINDOW)
try:
 import time;time.sleep(.4);run(new,"install",1);run(new,"uninstall",1);check(owned.poll() is None,"selected local backend remains running, never terminated");verify(old_manifest)
finally:
 owned.terminate();owned.wait(timeout=10)
run(new,"install");verify(new_manifest);check(before==snapshot(),"upgrade preserves data, profiles and other plugins")
run(new,"install");verify(new_manifest);run(new,"uninstall");check(not plug.exists(),"new remove complete");check(before==snapshot(),"new uninstall preserves all data")
# Upgrade refuses modified old content, does not overwrite unknown data
seed_old();p=plug/"data/app/server.cjs";original=p.read_bytes();p.write_bytes(original+b"\n// changed QA")
run(new,"install",1);check(p.read_bytes()==original+b"\n// changed QA","modified previous installation retained")
run(new,"uninstall",1);check(p.read_bytes()==original+b"\n// changed QA","modified previous uninstall refused")
p.write_bytes(original);verify(old_manifest)
# Latest installer can uninstall exact previous installation safely without first upgrading.
run(new,"uninstall");check(not plug.exists(),"exact previous removed by new setup");check(before==snapshot(),"all user state unchanged")
check(not any(x.name.startswith(".music-overlay-native-") for x in (obs/"plugins").iterdir()),"no rollback/stage remnants on success")
(d/"report.json").write_text(json.dumps({"checks":len(results),"passed":sum(v for _,v in results),"results":results},indent=2))
print("UPGRADE",sum(v for _,v in results),"/",len(results),str(d))
