"""Loopback only. Derive the UUID from the local listening port."""
import asyncio
import json
import os
from pathlib import Path
import ssl
import sys
import tempfile
import uuid

binary = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"simulator"))
sys.argv = sys.argv[:1]
import server

async def serve(reader, writer):
    try:
        data = await reader.readuntil(b"\r\n\r\n")
        if not data.startswith(b"GET /redfish/v1/ "):
            return
        i = writer.get_extra_info("sockname")[1]-18440
        body = json.dumps(dict(RedfishVersion="1.17.0", Name=f"Lab {i}",
                               UUID=str(uuid.uuid5(uuid.NAMESPACE_DNS, f"lab09-{i}")),
                               Managers={"@odata.id":"/redfish/v1/Managers"})).encode()
        writer.write(b"HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: "+
                     str(len(body)).encode()+b"\r\n\r\n"+body)
        await writer.drain()
    finally:
        writer.close()

async def main():
    print("nodes,discovery_ms,missing,client_cpu_ms,peak_MiB,db_growth_bytes,store_p95_ms",flush=True)
    for n in (1,10,100,1000):
        with tempfile.TemporaryDirectory() as tmp:
            prior = os.getcwd()
            try:
                os.chdir(tmp)
                server.certificate()
            finally:
                os.chdir(prior)
            ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            ctx.load_cert_chain(Path(tmp)/"test.pem",Path(tmp)/"test.key")
            listeners = []
            try:
                for i in range(n):
                    listeners.append(await asyncio.start_server(serve,"127.0.0.1",18441+i,ssl=ctx,backlog=2))
                proc = await asyncio.create_subprocess_exec(str(binary),str(n),cwd=tmp)
                try:
                    if await asyncio.wait_for(proc.wait(),180):
                        raise RuntimeError(f"Inventory check failed at {n} nodes")
                finally:
                    if proc.returncode is None:
                        proc.kill()
                        await proc.wait()
            finally:
                for listener in listeners:
                    listener.close()
                await asyncio.gather(*(listener.wait_closed() for listener in listeners))

asyncio.run(main())
