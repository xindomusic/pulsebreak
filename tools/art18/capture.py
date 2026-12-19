"""Import current hero and record fixed native Unreal evidence."""
import os, subprocess, sys
from pathlib import Path
root=Path(__file__).resolve().parents[2]
n=int(sys.argv[1]); out=root/f'qa/art18/attempt{n}';out.mkdir(parents=True,exist_ok=True)
env=dict(os.environ,DEVELOPER_DIR='/Applications/Xcode.app/Contents/Developer')
exe='/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor'
base=[exe,str(root/'unreal/PulsebreakUE.uproject')]
log=out/'import.log'
with (out/'launcher.log').open('w') as f:
 if '--skip-import' not in sys.argv:
  subprocess.run(base+['-unattended','-nosplash',f'-ExecutePythonScript={root}/tools/art18/import_hero.py',f'-abslog={log}'],env=env,stdout=f,stderr=subprocess.STDOUT)
  assert 'ART18_IMPORT_COMPLETE' in log.read_text(), 'Import did not complete'
 subprocess.run(base+['-game','-windowed','-ResX=1440','-ResY=900','-PulsebreakAuto',f'-PulsebreakShotDir={out}',f'-abslog={out}/game.log'],env=env,stdout=f,stderr=subprocess.STDOUT,check=True)
subprocess.run([sys.executable,str(root/'tools/art18/check_captures.py'),str(out)],check=True)
print('CAPTURE_COMPLETE',n)
