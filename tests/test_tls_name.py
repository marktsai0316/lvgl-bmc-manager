"""A certificate that does not list the node address is refused, and removed settings change nothing."""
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
env = dict(os.environ, BMC_LAB_ONETIME=secrets.token_hex(12))
for name in ("BMC_TLS_NAMES", "BMC_CA_FILE"):
    env.pop(name, None)
device = str(uuid.uuid5(uuid.NAMESPACE_DNS, "bmc-1.example.invalid"))
openssl = Path(r"C:\Program Files\Git\ucrt64\bin\openssl.exe")

with tempfile.TemporaryDirectory() as tmp:
    def check(folder, expected, **extra):
        result = subprocess.run([binary, device, "127.0.0.1:18441", expected], cwd=folder, env=dict(env, **extra), timeout=60)
        if result.returncode:
            raise RuntimeError(f"{folder.name} {extra} expected {expected}")

    for case, names in (("listed", "IP:127.0.0.1"), ("other-name", "IP:192.0.2.17,DNS:bmc.example.invalid")):
        folder = Path(tmp)/case
        folder.mkdir()
        config = folder/"nodes.json"
        config.write_text(json.dumps(dict(count=1, base=18440, ssdp_off=[1], cert_names=names)))
        proc = subprocess.Popen([sys.executable, server, config], cwd=folder, env=env, stdout=subprocess.PIPE)
        try:
            if proc.stdout.readline().strip()!=b"READY":
                raise RuntimeError("Simulator failed to start")
            if case=="listed":
                check(folder, "ok")
                # 名稱相符但憑證不受信任，仍須拒絕。指定 CA 的舊設定也不可放行。
                other = folder/"other"
                other.mkdir()
                subprocess.run([str(openssl) if openssl.exists() else "openssl", "req", "-config", folder/"test.cnf", "-x509",
                                "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj", "/CN=other", "-addext",
                                "subjectAltName=IP:127.0.0.1", "-keyout", other/"test.key", "-out", other/"test.pem"],
                               check=True, stderr=subprocess.PIPE)
                check(other, "fail")
                check(other, "fail", BMC_CA_FILE=str(folder/"test.pem"))
            else:
                check(folder, "fail")
                # 改用其他名稱核對的舊設定已移除。
                check(folder, "fail", BMC_TLS_NAMES="127.0.0.1=192.0.2.17")
                check(folder, "fail", BMC_TLS_NAMES="127.0.0.1=bmc.example.invalid", BMC_CA_FILE=str(folder/"test.pem"))
        finally:
            proc.terminate()
            proc.wait(timeout=5)
print("PASS listed address, other name, untrusted certificate, removed settings ignored")
