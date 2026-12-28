"""One loopback node whose certificate does not list its own address."""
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
env.pop("BMC_TLS_NAMES", None)
device = str(uuid.uuid5(uuid.NAMESPACE_DNS, "bmc-1.example.invalid"))
cases = [
    (None, "fail"),  # 未設定時維持原本的嚴格核對
    ("127.0.0.1=192.0.2.17", "ok"),
    ("127.0.0.1=bmc.example.invalid", "ok"),
    ("192.0.2.1=192.0.2.9,127.0.0.1=192.0.2.17", "ok"),
    ("127.0.0.1=192.0.2.18", "fail"),  # 憑證沒有這個名稱
    ("127.0.0.1=other.example.invalid", "fail"),
    ("127.0.0.2=192.0.2.17", "fail"),  # 設定屬於其他位址
    ("127.0.0.1=192.0.2.17/x", "fail"),  # 格式不符
    ("127.0.0.1=", "fail"),
    ("", "fail"),
]
with tempfile.TemporaryDirectory() as tmp:
    config = Path(tmp)/"nodes.json"
    config.write_text(json.dumps(dict(count=1, base=18440, ssdp_off=[1],
                                      cert_names="IP:192.0.2.17,DNS:bmc.example.invalid")))
    proc = subprocess.Popen([sys.executable, server, config], cwd=tmp, env=env, stdout=subprocess.PIPE)
    try:
        if proc.stdout.readline().strip()!=b"READY":
            raise RuntimeError("Simulator failed to start")
        for names, expected in cases:
            case = env if names is None else dict(env, BMC_TLS_NAMES=names)
            result = subprocess.run([binary, device, "127.0.0.1:18441", expected], cwd=tmp, env=case, timeout=60)
            if result.returncode:
                raise RuntimeError(f"Case {names!r} expected {expected}")
        # 名稱相符但憑證不受信任，仍須拒絕。
        trusted = Path(tmp)/"test.pem"
        other = Path(tmp)/"other"
        other.mkdir()
        openssl = Path(r"C:\Program Files\Git\ucrt64\bin\openssl.exe")
        subprocess.run([str(openssl) if openssl.exists() else "openssl", "req", "-config", Path(tmp)/"test.cnf", "-x509",
                        "-newkey", "rsa:2048", "-nodes", "-days", "2", "-subj", "/CN=other", "-addext",
                        "subjectAltName=IP:192.0.2.17", "-keyout", other/"test.key", "-out", other/"test.pem"],
                       check=True, stderr=subprocess.PIPE)
        result = subprocess.run([binary, device, "127.0.0.1:18441", "fail"], cwd=other,
                                env=dict(env, BMC_TLS_NAMES="127.0.0.1=192.0.2.17"), timeout=60)
        if result.returncode:
            raise RuntimeError("Untrusted certificate accepted")
        print("PASS strict default, mapped names, wrong names, malformed entries, untrusted certificate")
    finally:
        proc.terminate()
        proc.wait(timeout=5)
