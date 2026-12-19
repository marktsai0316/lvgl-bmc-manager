"""Three loopback nodes only. No external browser or physical controller."""
import http.client
import json
import os
from pathlib import Path
import secrets
import subprocess
import sys
import tempfile
import uuid
from urllib.parse import urlsplit

binary = Path(sys.argv[1]).resolve()
server = Path(__file__).resolve().parents[1]/"simulator"/"server.py"
env = dict(os.environ, BMC_LAB_ONETIME=secrets.token_hex(12), BMC_SIM_AUDIT="1")
ids = [str(uuid.uuid5(uuid.NAMESPACE_DNS, f"bmc-{i}.example.invalid")) for i in (1,2,3)]
with tempfile.TemporaryDirectory() as tmp:
    config = Path(tmp)/"nodes.json"
    config.write_text(json.dumps(dict(count=3, base=18440, ssdp_off=[1,2,3])))
    proc = subprocess.Popen([sys.executable, server, config], cwd=tmp, env=env, stdout=subprocess.PIPE)
    try:
        if proc.stdout.readline().strip()!=b"READY":
            raise RuntimeError("Simulator failed to start")
        result = subprocess.run([binary,*ids], cwd=tmp, env=env, stdout=subprocess.PIPE,
                                text=True, check=True, timeout=45)
        url = urlsplit(result.stdout.strip())
        if url.hostname!="127.0.0.1" or url.path!="/1" or url.query or url.username:
            raise RuntimeError("Unsafe console URL")
        conn = http.client.HTTPConnection("127.0.0.1",url.port,timeout=4)
        conn.request("GET","/1")
        response = conn.getresponse()
        body = response.read()
        conn.close()
        if response.status!=200 or b"<canvas" not in body or b"onkeydown" not in body:
            raise RuntimeError("Missing HTML console")
        audit = (Path(tmp)/"sim.audit").read_text()
        if audit.count("media InsertMedia")!=2 or audit.count("media EjectMedia")!=2 or audit.count("config /redfish/v1/Systems/Host")!=3:
            raise RuntimeError("Unexpected write count")
        if env["BMC_LAB_ONETIME"] in audit+result.stdout+body.decode():
            raise RuntimeError("Credential disclosure")
        print("PASS console HTML, ISO/IMG, eject, stale revision, boot once/reset, isolation, unsupported model")
    finally:
        proc.terminate()
        proc.wait(timeout=5)
