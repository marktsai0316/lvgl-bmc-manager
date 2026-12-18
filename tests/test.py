"""隔離測試所用的暫存金鑰與憑證。"""
from pathlib import Path
import secrets, sqlite3, json, os, subprocess as sp, sys, tempfile
manager = Path(sys.argv[1]).resolve()
server = Path(__file__).resolve().parents[1]/'simulator'/'server.py'

def run(*args,code=0):
    proc=sp.run([manager,*args],capture_output=True,text=True,timeout=35)
    print(args,proc.returncode,proc.stdout[:150],proc.stderr[:350],flush=True)
    assert proc.returncode==code
    return proc.stdout

original=Path.cwd()
with tempfile.TemporaryDirectory() as d:
    os.chdir(d)
    os.environ.update(BMC_LAB_ONETIME=secrets.token_hex(6),BMC_SIM_AUDIT='1',SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software')
    p=sp.Popen([sys.executable,server],stdout=sp.PIPE)
    try:
        assert p.stdout.readline().strip()==b'READY'
        run('--scope','127.0.0.1/8',code=2)
        assert 'cancelled=1' in run('--cancel-test')
        a=run('--scan')
        assert 'nodes=10 ssdp=8 failed=0 conflicts=0' in a
        assert len(set(row.split()[0] for row in a.splitlines()[1:]))==10
        assert run('--scan')==a
        first=run('--smoke')
        assert 'GUI nodes=10' in first and 'restored=0' in first and 'managed=1' in first
        assert Path('sim.audit').read_text().splitlines()==['login','login','logout']
        db=sqlite3.connect('lab.sqlite')
        assert db.execute('select profile,user,model,firmware,health from devices').fetchall()==[('Lab','operator','Lab Controller','2.0.1','OK')]
        assert [r[1] for r in db.execute('pragma table_info(devices)')]==['uuid','name','endpoint','profile','user','model','firmware','health']
        db.close()
        assert os.environ['BMC_LAB_ONETIME'].encode() not in Path('lab.sqlite').read_bytes()
        os.environ['BMC_TEST_REMOVE']='1'
        again=run('--smoke')
        assert 'restored=1' in again and 'managed=1' in again
        db=sqlite3.connect('lab.sqlite')
        assert db.execute('select count(*) from devices').fetchone()==(0,)
        db.close()
        assert Path('sim.audit').read_text().splitlines()==['login','login','logout']*2
        if os.getenv('BMC_CAPTURE'):
            (original/'dashboard.bmp').write_bytes(Path('dashboard.bmp').read_bytes())
        Path('test.pem').rename('untrusted.pem')
        assert 'nodes=0 ssdp=0 failed=10' in run('--scan')
    finally:
        p.terminate()
        p.wait(timeout=5)
        os.chdir(original)
    cfg=json.loads((server.parent/'nodes.json').read_text())
    cfg['duplicate']=10
    settings=Path(d)/'duplicate.json'
    settings.write_text(json.dumps(cfg))
    p=sp.Popen([sys.executable,server,settings],cwd=d,stdout=sp.PIPE)
    try:
        assert p.stdout.readline().strip()==b'READY'
        os.chdir(d)
        assert 'nodes=9 ssdp=7 failed=0 conflicts=1' in run('--scan')
    finally:
        os.chdir(original)
        p.terminate()
        p.wait(timeout=5)



