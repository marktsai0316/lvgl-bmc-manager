"""Silent addresses must not hold up discovery, and results must not depend on who answers first."""
import json
import os
from pathlib import Path
import secrets
import socket
import subprocess
import sys
import tempfile

binary = Path(sys.argv[1]).resolve()
server = Path(__file__).resolve().parents[1]/"simulator"/"server.py"
env = dict(os.environ, BMC_LAB_ONETIME=secrets.token_hex(12))
silent = 45

def parsed(text):
    out = subprocess.run([binary, "--range", text], capture_output=True, text=True, timeout=20)
    assert out.returncode in (0, 3), (text, out.returncode)
    return out.stdout.split() if out.returncode==0 else None

base = 0xC0000200  # 192.0.2.0
for text, expected in {
    "192.0.2.0/24": ("192.0.2.0/24", base+1, 254),
    "192.0.2.77/24": ("192.0.2.0/24", base+1, 254),
    " 192.0.2.7 ": ("192.0.2.7/32", base+7, 1),
    "192.0.2.7/31": ("192.0.2.6/31", base+6, 2),
    "192.0.2.77/28": ("192.0.2.64/28", base+65, 14),
}.items():
    assert parsed(text)==[expected[0], "0", str(expected[1]), str(expected[2])], (text, parsed(text))
for text in ("", " ", "/", "/24", "192.0.2", "192.0.2.256", "192.0.2.0/23", "192.0.2.0/33", "192.0.2.0/", "192.0.2.0/24/24",
             "192.0.2.1,192.0.2.2", "0.0.0.0/24", "224.0.0.1", "example.invalid"):
    assert parsed(text) is None, (text, parsed(text))

with tempfile.TemporaryDirectory() as tmp:
    config = Path(tmp)/"nodes.json"
    # 第 3 台與第 1 台識別碼相同，第 5 台不發公告。
    config.write_text(json.dumps(dict(count=5, base=18440, duplicate=3, ssdp_off=[5])))
    proc = subprocess.Popen([sys.executable, server, config], cwd=tmp, env=env, stdout=subprocess.PIPE)
    held = []

    def run(cancel):
        out = subprocess.run([binary, str(5+silent), str(cancel)], cwd=tmp, env=env, capture_output=True,
                             text=True, timeout=170, check=True).stdout.splitlines()
        first = out[0].split()
        return [int(x) for x in first[:4]], first[4:], out[1:]

    try:
        if proc.stdout.readline().strip()!=b"READY":
            raise RuntimeError("Simulator failed to start")
        # 接受連線但不回應，每個位址都要等到逾時。
        for i in range(silent):
            held.append(socket.create_server(("127.0.0.1", 18446+i)))
        results = [run(0) for _ in range(2)]
        for (ms, failed, conflicts, issues), nodes, names in results:
            assert names==["Lab BMC 01", "Lab BMC 02", "Lab BMC 04", "Lab BMC 05"], names
            assert (failed, conflicts, issues)==(silent, 1, 0), (failed, conflicts, issues)
            assert nodes==["127.0.0.1:18441+", "127.0.0.1:18442+", "127.0.0.1:18444+", "127.0.0.1:18445"], nodes
            # 逐一檢查至少需要 45 x 2.5 秒。
            assert ms<30000, ms
        (stopped, failed, _, _), _, _ = run(1500)
        assert failed<silent and stopped<min(r[0][0] for r in results), (stopped, failed)
        print("PASS", [r[0][0] for r in results], "ms, cancelled after", stopped, "ms with", failed, "checked")
    finally:
        for s in held:
            s.close()
        proc.terminate()
        proc.wait(timeout=5)
