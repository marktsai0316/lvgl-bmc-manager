"""Opt-in offline test, never starts a network client or simulator."""
import os
from pathlib import Path
import platform
import secrets
import subprocess
import sys
import tempfile

binary = Path(sys.argv[1]).resolve()
secret = secrets.token_hex(20)
env = dict(os.environ, TEST071_ID=secrets.token_hex(16), TEST071_VALUE=secret)
print(platform.version(), flush=True)
with tempfile.TemporaryDirectory() as tmp:
    def run(mode):
        subprocess.run([binary, mode], cwd=tmp, env=env, check=True, timeout=20)
        print(mode, "PASS", flush=True)

    try:
        for phase in ("create", "replace", "read"):
            run(phase)
    except subprocess.CalledProcessError:
        sys.exit(1)
    finally:
        try:
            if Path("cleanup-needed").exists():
                run("cleanup")
        except subprocess.CalledProcessError:
            sys.exit(1)
    for path in Path(tmp).glob("test.sqlite*"):
        if secret.encode() in path.read_bytes():
            raise RuntimeError("Secret in SQLite")
    print("SQLite PASS")
