"""Five loopback nodes only: sensor paging, limits, absent sensors and state codes."""
import json
import os
from pathlib import Path
import secrets
import sqlite3
import subprocess
import sys
import tempfile
import uuid

binary = Path(sys.argv[1]).resolve()
server = Path(__file__).resolve().parents[1]/"simulator"/"server.py"
nodes = range(1, 6)
env = dict(os.environ, BMC_LAB_ONETIME=secrets.token_hex(12))
ids = [str(uuid.uuid5(uuid.NAMESPACE_DNS, f"bmc-{i}.example.invalid")) for i in nodes]
with tempfile.TemporaryDirectory() as tmp:
    config = Path(tmp)/"nodes.json"
    config.write_text(json.dumps(dict(count=len(ids), base=18440, ssdp_off=list(nodes), sensor_cases=True)))
    proc = subprocess.Popen([sys.executable, server, config], cwd=tmp, env=env, stdout=subprocess.PIPE)
    try:
        if proc.stdout.readline().strip()!=b"READY":
            raise RuntimeError("Simulator failed to start")
        subprocess.run([binary, *ids], cwd=tmp, env=env, check=True, timeout=60)
        db = sqlite3.connect(Path(tmp)/"sensors.sqlite")
        try:
            def changes(device):
                rows = db.execute("SELECT id,previous,current FROM alerts WHERE uuid=? ORDER BY ms,rowid", (device,))
                return {(sensor.rsplit("/", 1)[1], before, after) for sensor, before, after in rows}
            faults = {("RailLow", "OK", "Warning"), ("RailDead", "OK", "Critical")}
            fresh = faults|{("RailHigh", "OK", "Warning"), ("Silent", "OK", "Unknown"), ("CPU", "OK", "Absent"), ("Alarm", "OK", "Critical")}
            if changes("fresh")!=fresh:
                raise RuntimeError(f"Unexpected changes: {changes('fresh')}")
            upgraded = {("RailLow", "OK", "Warning"), ("RailDead", "OK", "Critical"),
                        ("RailHigh", "OK", "Warning"), ("Silent", "OK", "Unknown"),
                        ("Slot", "OK", "Unknown"), ("Spare", "OK", "Unknown"),
                        ("Alarm", "OK", "Unknown"), ("Alarm", "Unknown", "Critical")}
            if changes("upgraded")!=upgraded:
                raise RuntimeError(f"Unexpected upgrade changes: {changes('upgraded')}")
        finally:
            db.close()
        print("PASS paging, incomplete lists, both limits, absent, disabled, state codes, upgrade history")
    finally:
        proc.terminate()
        proc.wait(timeout=5)
