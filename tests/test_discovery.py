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

# 只查詢路由表，不送出封包。沒有路由時輸出空白。
for target in ("192.0.2.7", "127.0.0.1"):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        try:
            probe.connect((target, 1900))
            expected = probe.getsockname()[0]
        except OSError:
            expected = ""
    out = subprocess.run([binary, "--local", target], capture_output=True, text=True, timeout=20, check=True)
    assert out.stdout.strip()==expected, target

service = "urn:dmtf-org:service:redfish-rest:1"

def announced(headers, status="HTTP/1.1 200 OK", ep="192.0.2.7"):
    packet = "\r\n".join([status, *headers, "", ""]).encode()
    out = subprocess.run([binary, "--announce", ep], input=packet, capture_output=True, timeout=20, check=True)
    return out.stdout.strip()==b"1"

st, root = f"ST:{service}", "https://192.0.2.7/redfish/v1/"
upnp = "LOCATION:http://192.0.2.7:1900/device.xml"
for expected, headers in (
    (True, [st, f"USN:uuid:x::{service}", f"AL:{root}", "EXT:"]),
    (True, [st, upnp, f"AL:{root}"]),
    (True, [f"AL:{root}", upnp, f"ST:{service}:4"]),
    (True, [f"st: {service}", f"al:  {root.upper()}  "]),
    (True, [st, "AL:https://192.0.2.7:443/redfish/v1"]),
    (True, [st, "AL:https://192.0.2.7"]),
    (True, [st, f"LOCATION: {root}"]),
    (False, [f"ST:{service}0", f"AL:{root}"]),
    (False, ["ST:upnp:rootdevice", f"USN:uuid:x::{service}", f"AL:{root}"]),
    (False, [f"AL:{root}"]),
    (False, [st, upnp]),
    (False, [st, "AL:http://192.0.2.7/redfish/v1/"]),
    (False, [st, "AL:https://192.0.2.70/redfish/v1/"]),
    (False, [st, "AL:https://192.0.2.7:8443/redfish/v1/"]),
    (False, [st, "AL:https://192.0.2.7.example.invalid/"]),
    (False, [st, f"X-NOTE:al:{root}"]),
    (False, [st, "AL:"]),
):
    assert announced(headers)==expected, (expected, headers)
assert not announced([st, f"AL:{root}"], "NOTIFY * HTTP/1.1")

with tempfile.TemporaryDirectory() as tmp:
    config = Path(tmp)/"nodes.json"
    # 第 3 台與第 1 台識別碼相同，第 5 台不發公告，第 2 台改用 LOCATION。
    # 標頭名稱不分大小寫，過長、控制字元與非 ASCII 內容要整理，缺少的欄位留空。
    headers = {"1": {"X-MANUFACTURER": "Lab Systems", "X-MODEL": "Lab-BMC"},
               "2": {"x-manufacturer": " Lab\x01 \xe9Two ", "x-model": "M"*300},
               "4": {"X-MODEL": "Only-Model", "X-MODEL-ID": "ignored"}}
    config.write_text(json.dumps(dict(root_headers=headers, count=5, base=18440, duplicate=3, ssdp_off=[5], ssdp_location=[2])))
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
            assert names==["Lab BMC 01|Lab Systems|Lab-BMC", "Lab BMC 02|Lab Two|"+"M"*42, "Lab BMC 04||Only-Model", "Lab BMC 05||"], names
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
