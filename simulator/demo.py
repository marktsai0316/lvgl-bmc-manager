"""啟動隔離的本機展示，關閉 GUI 後一併關閉模擬器。"""
from pathlib import Path
import sys, tempfile, subprocess, secrets, os
base=Path(__file__).resolve().parent
exe=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else base.parent/'manager.exe'
with tempfile.TemporaryDirectory() as tmp:
    os.environ["BMC_LAB_ONETIME"]=secrets.token_hex(6)
    child=subprocess.Popen([sys.executable,base/'server.py'],cwd=tmp,stdout=subprocess.PIPE,creationflags=getattr(subprocess,"CREATE_NO_WINDOW",0))
    try:
        if child.stdout.readline().strip()!=b'READY':
            raise SystemExit('Simulator failed to start. Check OpenSSL and loopback ports.')
        subprocess.run([exe],cwd=tmp,check=True)
    finally:
        child.terminate()
        child.wait(timeout=5)

