from pathlib import Path
import subprocess,shutil,hashlib,os,json,uuid,time
import sys
r=Path(__file__).resolve().parents[1];qa=r/"qa";qa.mkdir(exist_ok=True);exe=Path(sys.argv[1]).resolve();base=Path(sys.argv[2]).resolve()/"bin/64bit";d=qa/("negative-"+uuid.uuid4().hex[:8]);d.mkdir()
obs=d/"OBS";bin=obs/"bin/64bit";bin.mkdir(parents=True)
for n in ["obs64.exe","obs.dll"]:shutil.copyfile(base/n,bin/n)
(obs/"portable_mode").write_bytes(b"");(obs/"plugins").mkdir();plug=obs/"plugins/music-overlay-native"
results=[]
def check(ok,label):
 results.append((label,bool(ok)));assert ok,label
def run(action,target=obs,expected=0):
 p=subprocess.run([str(exe),"--"+action,"--obs",str(target),"--portable"],stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=30,creationflags=subprocess.CREATE_NO_WINDOW)
 check(p.returncode==expected,action+" exit="+str(p.returncode)+" expected="+str(expected))
 return (p.stdout+p.stderr).decode("utf-8","replace")
# Real process name gate; the spawned program is our harmless isolated test helper, not OBS.
src=d/"SleepHelper.cs";src.write_text('[assembly:System.Reflection.AssemblyVersion("33.0.3.0")] [assembly:System.Reflection.AssemblyFileVersion("33.0.3.0")] [assembly:System.Reflection.AssemblyInformationalVersion("33.0.3")] public class P {public static void Main(){System.Threading.Thread.Sleep(120000);}}')
helper=bin/"obs64.exe";subprocess.run([r"C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe","/nologo","/target:exe","/platform:x64","/out:"+str(helper),str(src)],check=True)
p=subprocess.Popen([str(helper)],creationflags=subprocess.CREATE_NO_WINDOW)
try:
 time.sleep(.25);run("install",expected=1);check(not plug.exists(),"running OBS process name refusal leaves no files");check(p.poll() is None,"installer never terminates other process")
finally:
 p.terminate();p.wait(timeout=10)
run("install");check(plug.exists(),"install after helper closed")
p=subprocess.Popen([str(helper)],creationflags=subprocess.CREATE_NO_WINDOW)
try:
 time.sleep(.25);run("uninstall",expected=1);check(plug.exists(),"uninstall refuses active process");check(p.poll() is None,"installer does not kill process")
finally:p.terminate();p.wait(timeout=10)
run("uninstall")
# junction: only inside synthetic QA, no user directories touched.
link=d/"junction";subprocess.run(["cmd.exe","/d","/c","mklink","/J",str(link),str(obs)],check=True,stdout=subprocess.PIPE)
run("install",link,1);check(not plug.exists(),"junction refused without writing through")
os.rmdir(link) # remove only owned fixture junction, never target.
# incompatible machine
bad=d/"wrong-arch";b=bad/"bin/64bit";b.mkdir(parents=True)
shutil.copyfile(Path(r"C:\Windows\SysWOW64\notepad.exe"),b/"obs64.exe");shutil.copyfile(base/"obs.dll",b/"obs.dll")
run("install",bad,1);check(not (bad/"plugins").exists(),"32-bit rejected before writes")
# occupied non-directory parent
blocked=d/"blocked";b=blocked/"bin/64bit";b.mkdir(parents=True)
for n in ["obs64.exe","obs.dll"]:shutil.copyfile(base/n,b/n)
(blocked/"plugins").write_bytes(b"not-a-directory")
run("install",blocked,1);check((blocked/"plugins").read_bytes()==b"not-a-directory","occupied parent untouched")
(d/"report.json").write_text(json.dumps({"checks":len(results),"passed":sum(v for _,v in results),"results":results},indent=2))
print("INSTALLER NEGATIVE",sum(v for _,v in results),"/",len(results),str(d))
