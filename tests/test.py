"""隔離測試所用的暫存金鑰與憑證。"""
from pathlib import Path
import csv, re, secrets, sqlite3, json, os, subprocess as sp, sys, tempfile
manager = Path(sys.argv[1]).resolve()
server = Path(__file__).resolve().parents[1]/'simulator'/'server.py'

def run(*args,code=0):
    proc=sp.run([manager,'--lab',*args],capture_output=True,encoding='utf-8',errors='replace',timeout=60)
    print(args,proc.returncode,proc.stdout[:1600],proc.stderr[:350],flush=True)
    if proc.returncode!=code:print(proc.stdout[-6000:],flush=True)
    assert proc.returncode==code,proc.returncode
    return proc.stdout

def test_mailbox():
    import ssl,socket
    ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain('test.pem','test.key')
    with socket.socket() as listener:
        listener.bind(('127.0.0.1',18451))
        listener.listen(1)
        def receive():
            with ctx.wrap_socket(listener.accept()[0],server_side=True) as conn:
                conn.settimeout(8)
                conn.sendall(b'220 localhost\r\n')
                f=conn.makefile('rb')
                while line:=f.readline():
                    if line.startswith(b'DATA'):
                        conn.sendall(b'354 Start\r\n')
                        body=b''
                        while (part:=f.readline()) and part!=b'.\r\n': body+=part
                        Path('test-mail').write_bytes(body)
                    if line.startswith(b'QUIT'):
                        conn.sendall(b'221 Bye\r\n')
                        break
                    conn.sendall(b'250 localhost\r\n')
        import threading
        t=threading.Thread(target=receive,daemon=True)
        t.start()
        real=dict(BMC_NOTIFY='1',BMC_WEBHOOK='https://127.0.0.1:18441/test-event')
        os.environ.update(real)
        assert "power checks passed" in run("--power-test")
        for name in real: del os.environ[name]
        t.join(10)
        assert b'Fan speed below threshold' in Path('test-mail').read_bytes()
        assert Path('sim.audit').read_text().splitlines().count("test-webhook")==1

def check_texts():
    """裝置設定頁與其錯誤訊息都要有翻譯。清單列出只寫入稽核或只用於比對的文字。"""
    root=Path(__file__).resolve().parents[1]
    words=json.loads((root/'resources/languages/en-US.json').read_text(encoding='utf-8'))
    internal={"Power / Read",'Failed: ','Rejected: ','Dispatching: ','Accounts / Delete ','Accounts / Add ','Network / Static IPv4','Disabled, not deleted: ','Accepted, but','Unknown result',
        'Accepted, but the role or state differs. Reload and check.','BIOS   /   ','DHCP   ','Remote ','HTTP 4','HTTP 401','HTTP 404','Once ','Unknown: ','Verified: ','Skipped: unsupported','Skipped: identity or TLS','Skipped: preflight failed','Skipped: state changed','Skipped: permanent override','Skipped: already set','Accepted: not verified','Boot once ','Unknown: worker error','Rejected: HTTP 400','HTTP 405','HTTP 501','HTTP 412',
        'SSE   ','Add ','Delete ','Firmware ','Failed: version is ','Unknown: closed before the version was checked','Skipped: access denied','Indicator LED ','SSDP + HTTPS','Every ','Last ','Stopped: Live turned off','Redfish   /   ','Preferences saved'}
    missing=[]
    for name in ('config_ui.inc','config_json.inc','config_entry.inc','account_ui.inc','account_rules.h','account_redfish.inc','config_reader.inc','bios_reader.inc','time_redfish.inc','time_values.h','remote_ui.inc','remote_reader.inc','remote_support.inc','boot_redfish.inc','hardware_ui.inc','led_page.inc',
        'event_ui.inc','power_ui.inc','firmware_ui.inc','firmware_install_ui.inc','detail.inc','monitor.inc','dashboard.inc','query112.inc','watch_filter.inc','solo_ui.inc','batch_login.inc','settings_runtime.inc','overview.inc'):
        for text in re.findall(r'"((?:[^"\\]|\\.)*)"',(root/'src'/name).read_text(encoding='utf-8')):
            if re.match(r'[A-Z][A-Za-z]*[ ,.:]',text) and text not in words and text not in internal:missing.append(name+': '+text)
    assert not missing,missing
check_texts()
original=Path.cwd()
with tempfile.TemporaryDirectory() as d:
    os.chdir(d)
    os.environ.update(BMC_DATA_DIR=d,BMC_LAB_ONETIME=secrets.token_hex(6),BMC_SIM_AUDIT='1',SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software')
    p=sp.Popen([sys.executable,server],stdout=sp.PIPE)
    try:
        assert p.stdout.readline().strip()==b'READY'
        run('--scope','127.0.0.1/8',code=2)
        # 未指定範圍時預設為實體網段，--smoke 會在探索前拒絕執行
        assert sp.run([manager,'--smoke'],timeout=35).returncode==2
        assert 'cancelled=1' in run('--cancel-test')
        a=run('--scan')
        assert 'nodes=10 ssdp=8 failed=0 conflicts=0' in a
        assert len(set(row.split()[0] for row in a.splitlines()[1:]))==10
        assert run('--scan')==a
        first=run('--smoke')
        port=sqlite3.connect('lab.sqlite').execute("select substr(endpoint,-5) from devices").fetchone()[0]
        session=['login','login',f'led {port} Blinking',f'led {port} Lit','logout']
        assert 'GUI nodes=10' in first and 'restored=0' in first and 'managed=1' in first
        assert Path('sim.audit').read_text().splitlines()==session
        db=sqlite3.connect('lab.sqlite')
        cpu=[53,55,59,63,68,73,81,85,94,91,83,76,66,61,58,54]
        assert db.execute('select count(*),count(distinct id) from samples').fetchone()==(112,7)
        assert db.execute("select min(value),avg(value),max(value) from samples where name='CPU temperature'").fetchone()==(min(cpu),sum(cpu)/16,max(cpu))
        alerts=db.execute("select previous,current from alerts where id like '%/CPU' order by ms").fetchall()
        assert alerts==[('OK','Warning'),('Warning','Critical'),('Critical','Warning'),('Warning','OK')]
        exported=next(Path('.').glob('sensors-*.csv'))
        with exported.open(encoding='utf8') as f:
            rows=list(csv.DictReader(f))
        assert [float(r['value']) for r in rows]==cpu
        assert [(int(r['unix_ms']),r['state']) for r in rows]==db.execute("select ms,state from samples where id like '%/CPU' order by ms").fetchall()
        assert db.execute("select count(*) from limits").fetchone()==(0,)
        # 插入過期的測試讀值，確認下次開啟時會清理
        db.execute("insert into samples(uuid,id,ms) values('expired','old',1)")
        db.commit()
        assert db.execute('select profile,user,model,firmware,health from devices').fetchall()==[('Lab','operator','Lab Controller','2.0.1','OK')]
        assert db.execute('select m.type,m.name,m.manager_uuid<>m.uuid,length(m.manager_uuid) from managers m join devices d on d.uuid=m.uuid').fetchall()==[('BMC','Lab Manager',1,36)]
        assert db.execute('select h.manufacturer,h.model,h.system_uuid not in (d.uuid,m.manager_uuid),length(h.system_uuid) from hosts h join devices d on d.uuid=h.uuid join managers m on m.uuid=h.uuid').fetchall()==[('Lab Systems','Lab Server',1,36)]
        assert db.execute('select b.name,b.value from details b join devices d on d.uuid=b.uuid').fetchall()==[('bios','1.6.0')]
        assert db.execute("select a.mac=printf('02:00:00:00:01:%02X',substr(d.endpoint,instr(d.endpoint,':')+1)%256) from macs a join devices d on d.uuid=a.uuid").fetchall()==[(1,)]
        assert db.execute('select n.name,d.name<>n.name from names n join devices d on d.uuid=n.uuid').fetchall()==[('機房 A',1)]
        assert db.execute("select result like '%-> 機房 A / %' from power_log where action='Rename device'").fetchall()==[(0,),(1,),(0,),(0,)]
        led=db.execute("select action,substr(result,1,instr(result,' / ')-1) from power_log where action like 'Indicator LED%' order by id").fetchall()
        assert led==[('Indicator LED Blinking','Dispatching'),('Indicator LED Blinking','Verified: Lit > Blinking'),('Indicator LED Lit','Dispatching'),('Indicator LED Lit','Verified: Blinking > Lit')],led
        assert [r[1] for r in db.execute('pragma table_info(devices)')]==['uuid','name','endpoint','profile','user','model','firmware','health']
        db.close()
        assert os.environ['BMC_LAB_ONETIME'].encode() not in Path('lab.sqlite').read_bytes()
        if os.getenv('BMC_CAPTURE'):
            (original/'first.bmp').write_bytes(Path('dashboard.bmp').read_bytes())
        os.environ['BMC_TEST_REMOVE']='1'
        again=run('--smoke')
        assert 'restored=1' in again and 'managed=1' in again
        db=sqlite3.connect('lab.sqlite')
        assert db.execute('select count(*) from samples').fetchone()==(224,)
        assert db.execute('select count(*) from alerts').fetchone()==(8,)
        assert db.execute('select count(*) from devices').fetchone()==(0,)
        assert db.execute('select count(*) from managers').fetchone()==(0,)
        assert db.execute('select count(*) from names').fetchone()==(0,)
        assert db.execute('select count(*) from hosts').fetchone()==(0,)
        assert db.execute('select count(*) from macs').fetchone()==(0,)
        assert db.execute('select count(*) from details').fetchone()==(0,)
        assert db.execute("select count(*) from power_log where action='Rename device'").fetchone()==(9,)
        db.close()
        assert Path('sim.audit').read_text().splitlines()==session*2
        if os.getenv('BMC_CAPTURE'):
            for name in ('dashboard','trust-button','trust-remove','remove-device','discovered-name'):
                (original/(name+'.bmp')).write_bytes(Path(name+'.bmp').read_bytes())
        test_mailbox()
        if os.getenv("BMC_CAPTURE"):
            (original/"power.bmp").write_bytes(Path("power.bmp").read_bytes())
            for name in ("events","events-long","events-detail","events-scroll","events-clear","events-top","events-menu","events-device","events-quiet"):
                (original/(name+".bmp")).write_bytes(Path(name+".bmp").read_bytes())
            for kind in ("config","power","remote","schedules","inventory","locator","event","events","groups","audit","firmware","lang","light"):
                for item in Path(".").glob(kind+"-*.bmp"):(original/item.name).write_bytes(item.read_bytes())
            for name in ("settings","review","accounts","accounts-list","account-add","account-problem","account-delete","network","time","time-review","time-done","firmware-devices","firmware-support","install-review","install-progress","install-signin","install-done","audit","audit-folded","firmware-library","config-devices","groups-list","groups-empty","groups-hint","monitoring-groups","groups-added","groups","power-list","inventory"):
                (original/(name+".bmp")).write_bytes(Path(name+".bmp").read_bytes())
        assert "127.0.0.2:18441" in run("--scan")
        writes=[line for line in Path("sim.audit").read_text().splitlines() if line.startswith("config ")]
        assert writes==["config /redfish/v1/"+p for p in ["Systems/Host/Bios/Settings","AccountService/Accounts/2","Managers/BMC","Managers/BMC/NetworkProtocol","Managers/BMC/NetworkProtocol","Managers/BMC/NetworkProtocol","Managers/BMC/NetworkProtocol","Managers/BMC","Managers/BMC",*["Systems/Host"]*2,*["Systems/Host/SD"]*3,"Managers/BMC/EthernetInterfaces/eth0","Managers/BMC/EthernetInterfaces/eth0","Managers/BMC/EthernetInterfaces/eth0"]],writes
        changes=[line for line in Path("sim.audit").read_text().splitlines() if line.startswith("account ")]
        assert changes==["account 18441 add backup-tool","account 18441 add lostreply","account 18441 add adjusted","account 18441 add keeper","account 18441 delete backup-tool",
            "account 18442 slot 5 UserName,Password,RoleId,Enabled","account 18442 slot 6 UserName,Password,RoleId,Enabled","account 18442 slot 5 Enabled","account 18442 slot 5 UserName"],changes
        assert [line for line in Path("sim.audit").read_text().splitlines() if line.startswith("bios password")]==["bios password 18441"]*2
        # 測試密碼不可留在資料庫、稽核或資料目錄的任何檔案。
        for item in Path(".").rglob("*"):
            if item.is_file():assert b"Lab-only-12345" not in item.read_bytes() and b"no-digits-here" not in item.read_bytes(),item
        rows=json.loads(next(Path(".").glob("events-*.json")).read_text(encoding="utf-8"))
        with next(Path(".").glob("events-*.csv")).open(encoding="utf-8",newline="") as f:
            assert rows==list(csv.DictReader(f))
        assert [(r["severity"],r["notify"],r["source"]) for r in rows]==[("OK","1","Log"),("Critical","0","Log"),("Critical","1","SSE")]
        assert rows[2]["acknowledged"]=="1"
        posts=[line for line in Path('sim.audit').read_text().splitlines() if line.startswith("power ")]
        assert posts==["power 18441 "+v for v in ("ForceOff False","On False","GracefulRestart False","ForceRestart False","PowerCycle False","Nmi False","GracefulRestart True","GracefulShutdown False","On False")],posts
        db=sqlite3.connect("power.sqlite")
        assert db.execute("select count(*) from events where k='old'").fetchone()==(0,)
        assert db.execute("select count(*) from events where ack=1").fetchone()==(2,)
        assert db.execute("select count(distinct job) from config_backup").fetchone()==(28,)
        assert db.execute("select count(*) from power_log where job<>1 and (action like 'Accounts / Add %' or action like 'Accounts / Delete %')").fetchone()==(24,)
        assert db.execute("select count(*) from devices where endpoint='127.0.0.2:18441'").fetchone()==(1,)
        assert db.execute("select count(*) from power_log where action like 'Network%' and result like 'Verified%'").fetchone()==(2,)
        assert db.execute("select count(*) from devices where endpoint='127.0.0.1:18442'").fetchone()==(1,)
        assert db.execute("select count(*) from power_log where result like 'Unverified address%'").fetchone()==(1,)
        assert json.loads(next(Path(".").glob("bios-[0-9]*.json")).read_text())["Pending"]=={"BootMode":"Legacy"}
        outcomes=[r[0] for r in db.execute("select result from power_log")]
        db.close()
        # Verify attribution independently from the operation result.
        records=[value.rpartition(" / ") for value in outcomes]
        actors={actor for _,_,actor in records}
        expected_actor=Path("access09/users.txt").read_text().split()[0]
        assert actors=={expected_actor} and expected_actor.startswith("os:") and all(sep for _,sep,_ in records)
        outcomes=[result for result,_,_ in records]
        assert outcomes.count("Verified: reset")==8 and outcomes.count("Cancelled")==3,outcomes
        assert {"Accepted: NMI unverified","Skipped: unsupported; available: On, GracefulShutdown, GracefulRestart","Paused: restart","Missed: not replayed"}<=set(outcomes)
        assert os.environ["BMC_LAB_ONETIME"].encode() not in Path("power.sqlite").read_bytes()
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
