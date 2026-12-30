"""Run the C++ firmware checks against disposable HTTPS endpoints."""
import os
from pathlib import Path
import secrets
import subprocess
import sys
import tempfile

binary = Path(sys.argv[1]).resolve()
server = Path(__file__).resolve().parents[1]/"simulator"/"server.py"
env = dict(os.environ, BMC_LAB_ONETIME=secrets.token_hex(6), BMC_SIM_AUDIT="1")
with tempfile.TemporaryDirectory() as tmp:
    proc = subprocess.Popen([sys.executable, server], cwd=tmp, env=env, stdout=subprocess.PIPE)
    try:
        assert proc.stdout.readline().strip()==b"READY"
        subprocess.run([binary], cwd=tmp, env=env, check=True, timeout=55)
        audit=(Path(tmp)/"sim.audit").read_text().splitlines()
        assert [v for v in audit if v.startswith("firmware ")]==[
            "firmware 18443 BMC","firmware 18441 BMC","firmware 18442 BMC","firmware 18441 BIOS"]
        # 偵測只能讀取，最後一次模擬派送到第一次安裝之間不得有登入登出以外的紀錄。
        last=max(i for i,v in enumerate(audit) if v.startswith("firmware "))
        first=min(i for i,v in enumerate(audit) if v.startswith("install "))
        assert audit[last+1:first].count("logout")>=9
        assert not [v for v in audit[last+1:first] if v.split()[0] not in ("login","logout")],audit[last+1:first]
        # 每次安裝只送一次。內容改變或核對未通過時，BMC 不會收到完整的檔案。
        installs=[v.split() for v in audit if v.startswith("install ")]
        assert all(v[1]=="18450" for v in installs)
        kinds=["dropped" if v[2]=="dropped" else "incomplete" if v[2]=="incomplete" else "full" for v in installs]
        assert [k for k in kinds if k!="incomplete"]==["full","full","full","dropped","full","full","full"],installs
        assert kinds.count("incomplete")<=2,installs
    finally:
        proc.terminate()
        proc.wait(timeout=5)
