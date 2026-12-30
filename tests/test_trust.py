"""Confirm a fingerprint once, then block any other certificate before a password is sent."""
import json
import os
from pathlib import Path
import secrets
import subprocess
import sys
import tempfile
import uuid

binary = Path(sys.argv[1]).resolve()
server = Path(__file__).resolve().parents[1]/"simulator"/"server.py"
env = dict(os.environ, BMC_LAB_ONETIME=secrets.token_hex(12), BMC_SIM_AUDIT="1")
for name in ("BMC_TLS_NAMES", "BMC_CA_FILE"):
    env.pop(name, None)
device = str(uuid.uuid5(uuid.NAMESPACE_DNS, "bmc-1.example.invalid"))
endpoint = "127.0.0.1:18441"
openssl = Path(r"C:\Program Files\Git\ucrt64\bin\openssl.exe")

def fingerprint(folder):
    out = subprocess.run([str(openssl) if openssl.exists() else "openssl", "x509", "-in", folder/"test.pem", "-noout",
                          "-fingerprint", "-sha256"], check=True, capture_output=True, text=True).stdout
    return out.strip().split("=", 1)[1]

with tempfile.TemporaryDirectory() as tmp:
    # 用戶端目錄沒有 test.pem，因此沒有任何受信任的憑證。
    client = Path(tmp)/"client"
    client.mkdir()
    store = client/"bmc-trust.txt"

    def run(*args):
        result = subprocess.run([binary, *args], cwd=client, env=env, capture_output=True, text=True, timeout=60)
        if result.returncode:
            raise RuntimeError(f"{args}: {result.stderr}")
        return result.stdout.strip()

    def start(name, headers):
        folder = Path(tmp)/name
        folder.mkdir()
        config = folder/"nodes.json"
        config.write_text(json.dumps(dict(count=1, base=18440, ssdp_off=[1], cert_names="IP:192.0.2.17", root_headers={"1": headers})))
        proc = subprocess.Popen([sys.executable, server, config], cwd=folder, env=env, stdout=subprocess.PIPE)
        if proc.stdout.readline().strip()!=b"READY":
            raise RuntimeError("Simulator failed to start")
        return folder, proc

    def logins(folder):
        audit = folder/"sim.audit"
        return audit.read_text().splitlines().count("login") if audit.exists() else 0

    first, proc = start("first", {"X-MANUFACTURER": "Lab Systems", "X-MODEL": "Lab-BMC"})
    try:
        run("login", device, endpoint, "fail")
        assert logins(first)==0
        shown, subject, until, saved = run("inspect", endpoint).split("|")
        assert shown==fingerprint(first) and subject and until and not saved
        # 確認前就能顯示製造商與型號，但不儲存憑證，也不登入。
        assert run("issue", endpoint)==f"{endpoint}|{shown}||Lab Systems|Lab-BMC"
        assert not store.exists() and logins(first)==0
        run("login", device, endpoint, "fail")
        assert run("probe", endpoint)==device and not store.exists()
        run("remember", endpoint)
        assert fingerprint(first) in store.read_text()
        run("login", device, endpoint, "ok")
        assert logins(first)==1
        # 只對確認過的端點生效。
        good = store.read_text()
        store.write_text(good.replace(endpoint, "127.0.0.1:18442"))
        run("login", device, endpoint, "fail")
        # 損壞的項目不生效。
        for bad in (good.replace("BMC-TRUST-1", "OTHER"), good.replace("sha256//", "sha256//;"), good.rstrip()+" extra\n"):
            store.write_text(bad)
            run("login", device, endpoint, "fail")
        store.write_text(good)
        run("login", device, endpoint, "ok")
        assert logins(first)==2
    finally:
        proc.terminate()
        proc.wait(timeout=5)
    second, proc = start("second", {"X-MODEL": "Other-BMC"})
    try:
        assert fingerprint(second)!=fingerprint(first)
        run("login", device, endpoint, "fail")
        assert logins(second)==0
        shown, _, _, saved = run("inspect", endpoint).split("|")
        assert shown==fingerprint(second) and saved==fingerprint(first)
        # 憑證變更時同樣只供顯示，已確認的公鑰不變。
        assert run("issue", endpoint)==f"{endpoint}|{shown}|{saved}||Other-BMC"
        assert store.read_text()==good and logins(second)==0
        # 即使新憑證受系統信任，仍以確認過的公鑰為準。
        (client/"test.pem").write_bytes((second/"test.pem").read_bytes())
        run("login", device, endpoint, "fail")
        assert logins(second)==0
        run("remember", endpoint)
        run("login", device, endpoint, "ok")
        assert logins(second)==1
        # 取消後只移除該端點，並立即恢復為未確認。
        (client/"test.pem").unlink()
        store.write_text(store.read_text()+good.splitlines()[1].replace(endpoint, "127.0.0.1:18442")+"\n")
        run("forget", endpoint)
        assert [x.split()[0] for x in store.read_text().splitlines()]==["BMC-TRUST-1", "127.0.0.1:18442"]
        run("login", device, endpoint, "fail")
        assert logins(second)==1 and run("issue", endpoint).split("|")[2]==""
    finally:
        proc.terminate()
        proc.wait(timeout=5)
print("PASS unconfirmed, confirmed, other endpoint, damaged file, changed certificate, no password sent")
