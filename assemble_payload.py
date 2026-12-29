from pathlib import Path
import sys,shutil,hashlib
# Usage: python assemble_payload.py DLL NODE_DIRECTORY OUT_DIRECTORY
root=Path(__file__).resolve().parent
dll,node,out=[Path(x).resolve() for x in sys.argv[1:]]
assert dll.name=="music-overlay-native.dll" and dll.is_file()
assert not out.exists() and out.is_relative_to(root.resolve())
required=('core.cjs', 'media.cjs', 'media.ps1', 'local-clock.cjs', 'server.cjs', 'connectors/secure-vault.js', 'connectors/vlc-local.js', 'ui/dock.html', 'ui/dock.js', 'ui/core.js', 'ui/overlay.html', 'ui/overlay.js', 'ui/ui.css', 'ui/themes.css', 'ui/plate-metrics.js')
with (node/"node.exe").open("rb") as f:assert hashlib.file_digest(f,"sha256").hexdigest()=="48d1892809ac34d21aed7b21b3fbf6d6a4273b34a6637215e02f2d8fcefcb38e"
out.mkdir()
def copy(src,dest):
 assert src.is_file() and not src.is_symlink() and dest.resolve().is_relative_to(out)
 dest.parent.mkdir(parents=True,exist_ok=True)
 shutil.copyfile(src,dest)
copy(dll,out/dll.name)
for n in required:copy(root/"backend"/n,out/"data/app"/n)
for n in ["node.exe","LICENSE"]:copy(node/n,out/"data/runtime"/n)
# Include the actual native GPL notice and release readme alongside module data.
copy(root/"native/LICENSES/OBS-GPL-2.0.txt",out/"data/Native-COPYING")
copy(root/"installer/payload-README.md",out/"data/README.md")
print("Prepared",out)
