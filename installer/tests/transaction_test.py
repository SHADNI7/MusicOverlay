from pathlib import Path
import subprocess,shutil,hashlib,os,json,uuid
import sys
work=Path(__file__).resolve().parents[1];exe=Path(sys.argv[1]).resolve();base=Path(sys.argv[2]).resolve()/"bin/64bit"
(work/"qa").mkdir(exist_ok=True)
d=work/"qa"/("transaction-"+uuid.uuid4().hex[:8]);d.mkdir()
obs=d/"OBS";bin=obs/"bin/64bit";bin.mkdir(parents=True)
for n in ["obs64.exe","obs.dll"]:shutil.copyfile(base/n,bin/n)
(obs/"portable_mode.txt").write_text("");(obs/"config").mkdir();(obs/"config/scene.json").write_text("unchanged-scene");(obs/"plugins/unrelated").mkdir(parents=True);(obs/"plugins/unrelated/unrelated.dll").write_text("not ours")
plug=obs/"plugins/music-overlay-native";manifest=exe.parent/"payload.tsv"
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
original={p.relative_to(obs).as_posix():sha(p) for p in obs.rglob("*") if p.is_file()}
results=[]
def check(ok,label):
 results.append((label,bool(ok)));assert ok,label
def run(action,target=obs,expected=0):
 p=subprocess.run([str(exe),"--"+action,"--obs",str(target),"--portable"],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=30,creationflags=subprocess.CREATE_NO_WINDOW)
 check(p.returncode==expected,action+" exit="+str(p.returncode)+" expected="+str(expected))
 return (p.stdout+p.stderr).decode("utf-8","replace")
def installed():
 check(plug.is_dir(),"owned folder exists")
 check((plug/".music-overlay-install.tsv").read_bytes()==manifest.read_bytes(),"ownership manifest exact")
 for row in manifest.read_text().splitlines()[1:]:
  if not row:continue
  h,n,path=row.split("\t");p=plug/path;check(p.stat().st_size==int(n) and sha(p)==h,"exact "+path)
run("status")
run("install");installed();run("install");installed()
run("uninstall");check(not plug.exists(),"uninstall exact directory gone");run("uninstall")
check(original=={p.relative_to(obs).as_posix():sha(p) for p in obs.rglob("*") if p.is_file()},"other plugins, scenes, OBS files exact")
# conflict before install
plug.mkdir();(plug/"foreign.txt").write_text("foreign")
run("install",expected=1);check((plug/"foreign.txt").read_text()=="foreign","foreign folder preserved")
run("uninstall",expected=1);check((plug/"foreign.txt").read_text()=="foreign","foreign folder uninstall refused")
(plug/"foreign.txt").unlink();plug.rmdir()
# modified installed component
run("install");v=plug/"data/app/server.cjs";content=v.read_bytes();v.write_bytes(content+b"tamper")
run("install",expected=1);run("uninstall",expected=1);check(v.read_bytes()==content+b"tamper","modified owned component protected")
v.write_bytes(content);(plug/"foreign.txt").write_text("foreign");run("uninstall",expected=1);check((plug/"foreign.txt").read_text()=="foreign","unexpected extra file preserved")
(plug/"foreign.txt").unlink();run("uninstall")
# wrong version/invalid root: no writes
bad=d/"invalid";bad.mkdir();run("install",bad,1);check(list(bad.iterdir())==[],"invalid root no writes")
check(original=={p.relative_to(obs).as_posix():sha(p) for p in obs.rglob("*") if p.is_file()},"fixture restored exact")
(d/"report.json").write_text(json.dumps({"checks":len(results),"passed":sum(v for _,v in results),"results":results},indent=2))
print("INSTALLER TRANSACTION",sum(v for _,v in results),"/",len(results),str(d))
