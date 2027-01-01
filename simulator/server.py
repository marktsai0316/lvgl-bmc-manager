"""僅限回送介面的 Redfish 探索測試服務。"""
import http.server, socketserver, ssl, json, uuid, socket, threading, time, subprocess, shutil, os, sys
from pathlib import Path

root = Path(__file__).parent
cfg = json.loads((Path(sys.argv[1]) if len(sys.argv)>1 else root/'nodes.json').read_text())
host = '127.0.0.1'
st = 'urn:dmtf-org:service:redfish-rest:1'
if not 1 <= cfg['count'] <= 1000:
    raise ValueError('count')
class Server(http.server.ThreadingHTTPServer):
    """不反查主機名稱。Windows 反查 127.0.0.2 每次約需 4.5 秒，十台裝置會延遲 Demo 開啟約 45 秒。"""
    def server_bind(self):
        socketserver.TCPServer.server_bind(self)
        self.server_name,self.server_port=self.server_address[:2]
def manager_id(i):
    return str(uuid.uuid5(uuid.NAMESPACE_DNS,f'manager-{i}.example.invalid'))
def system_id(i):
    return str(uuid.uuid5(uuid.NAMESPACE_DNS,f'system-{i}.example.invalid'))
def ident(i):
    if i == cfg.get('duplicate'): i=1
    return str(uuid.uuid5(uuid.NAMESPACE_DNS, f'bmc-{i}.example.invalid'))

def certificate():
    exe = Path(r'C:\Program Files\Git\ucrt64\bin\openssl.exe')
    bundled = root.parent/'openssl.exe'
    if bundled.exists(): exe=bundled
    cmd = str(exe) if exe.exists() else shutil.which('openssl')
    Path('test.cnf').write_text('[req]\ndistinguished_name=dn\n[dn]\n')
    subprocess.run([cmd,'req','-config','test.cnf','-x509','-newkey','rsa:2048',
                    '-nodes','-days','2','-subj','/CN=localhost','-addext',
                    'subjectAltName='+cfg.get('cert_names','IP:127.0.0.1,IP:127.0.0.2,DNS:localhost'),'-keyout','test.key',
                    '-out','test.pem'],check=True,stderr=subprocess.PIPE,creationflags=getattr(subprocess,"CREATE_NO_WINDOW",0))

    # Disposable signing authority for this loopback demo only.
    import hashlib
    def sign(*args,data=None):
        return subprocess.run([cmd,*args],input=data,check=True,capture_output=True,
            creationflags=getattr(subprocess,"CREATE_NO_WINDOW",0)).stdout
    private=sign('genpkey','-algorithm','RSA','-pkeyopt','rsa_keygen_bits:2048')
    Path('lab-signing.pub').write_bytes(sign('pkey','-pubout',data=private))
    import tempfile
    with tempfile.TemporaryDirectory() as tmp:
        keyfile=Path(tmp)/'sign.key'
        keyfile.write_bytes(private)
        for kind,version in [('BMC','2.1.0'),('BIOS','1.7.0')]:
            folder=Path('firmware')/kind
            folder.mkdir(parents=True,exist_ok=True)
            image=f'LAB-{kind}-{version}'.encode()
            digest=hashlib.sha256(image).hexdigest()
            manifest=('\n'.join([kind,'Lab Controller',version,'Simulator release '+version,digest,''])).encode()
            (folder/'manifest').write_bytes(manifest)
            (folder/'image.bin').write_bytes(image)
            (folder/'signature').write_bytes(sign('dgst','-sha256','-sign',str(keyfile),
                str(folder/'manifest')))
            images[kind]=(image,version)

def sensor_case(node,path,base):
    """感測器回歸情境，只在設定 sensor_cases 時使用。無此資源時回傳 None。"""
    def item(key,reading,unit='',kind='',state='Enabled',**limits):
        data={'@odata.id':base+'/'+key,'Id':key,'Name':key,'Reading':reading,'Status':{'State':state}}
        if unit:data['ReadingUnits']=unit
        if kind:data['ReadingType']=kind
        if limits:data['Thresholds']={k:{'Reading':v} for k,v in limits.items()}
        return data
    volts=dict(LowerCaution=3,LowerCritical=2.9,UpperCaution=3.6,UpperCritical=3.7)
    first=[item('CPU',47,'Cel','Temperature',UpperCaution=95,UpperCritical=100),
           item('RailOK',3.3,'V','Voltage',**volts),item('RailLow',2.95,'V','Voltage',**volts),
           item('RailDead',2.5,'V','Voltage',**volts),item('RailHigh',3.65,'V','Voltage',**volts),
           item('Slot',None,'RPM','Rotational','Absent',LowerCaution=300,LowerCritical=200)]
    second=[item('Spare',None,state='Disabled'),item('Intrusion',128),item('Load',12,'','Percent'),
            item('Silent',None,'Cel','Temperature'),item('LastFan',1300,'RPM','Rotational',LowerCaution=300,LowerCritical=200),
            item('Door',None),item('Alarm',None)]
    # 狀態型感測器沒有讀值，由 Health 表示狀況。
    second[-2]['Status']['Health']='OK'
    second[-1]['Status']['Health']='Critical'
    for entry in first+second:
        if path==entry['@odata.id']:return entry
    # 第一頁只提供連結，第二頁內嵌讀值。
    links=[{'@odata.id':entry['@odata.id']} for entry in first]
    following={1:base+'?$skip=6',2:'/redfish/v1/Managers?$skip=6',3:base+'?$skip=6',5:base+'?$skip=6#next'}.get(node)
    if path==base:
        page={'Members':links,'Members@odata.count':len(first+second)}
        if following:page['Members@odata.nextLink']=following
        return page
    if path==base+'?$skip=6':
        page={'Members':second,'Members@odata.count':len(first+second)}
        if node==3:page['Members@odata.nextLink']=following
        return page
    return None

images={}
import secrets,math,datetime,re
sessions={}
lab_code=os.environ.get("BMC_LAB_ONETIME") or secrets.token_hex(6)
path='/redfish/v1/SessionService/Sessions'
account_uri='/redfish/v1/AccountService/Accounts'
roles=('Administrator','Operator','ReadOnly')
def audit(event):
    if os.getenv('BMC_SIM_AUDIT'):
        with open('sim.audit','a') as f:
            print(event,file=f)

system_uri='/redfish/v1/Systems/Host'
def hardware(n):
    """第 1 台內嵌電源供應器，第 2 台用 PowerSubsystem，第 3 台沒有讀取記憶體的權限，第 4 台起不提供。"""
    if n>3:return {}
    board='/redfish/v1/Chassis/Board'
    out={}
    def group(path,items,embed=False):
        for i in items:i['@odata.id']=path+'/'+i['Id'];i.setdefault('Status',{'State':'Enabled','Health':'OK'})
        out.update({i['@odata.id']:i for i in items})
        out[path]={'Members':[i if embed else {'@odata.id':i['@odata.id']} for i in items]}
    serial=lambda kind,i:f'LAB-{kind}-{n}{i:02d}'
    group(system_uri+'/Processors',[{'Id':f'CPU{i}','Name':f'Processor {i}','Socket':f'CPU{i}','Manufacturer':'Lab Silicon','Model':'Lab CPU 32C','SerialNumber':serial('CPU',i),'TotalCores':32,'TotalThreads':64,'MaxSpeedMHz':3800} for i in (1,2)])
    dimms=[{'Id':f'DIMM{i}','Name':f'Memory {i}','DeviceLocator':f'DIMM_A{i}','Manufacturer':'Lab Memory','PartNumber':'LM-64G ','SerialNumber':serial('MEM',i),'CapacityMiB':65536,'MemoryDeviceType':'DDR5','OperatingSpeedMhz':4800} for i in range(1,5)]
    dimms.append({'Id':'DIMM5','Name':'Memory 5','DeviceLocator':'DIMM_A5','Status':{'State':'Absent'}})
    group(system_uri+'/Memory',dimms,embed=n==2)
    drives=[{'Id':f'NVMe{i}','Name':f'NVMe {i}','Manufacturer':'Lab Storage','Model':'LS-3840','SerialNumber':serial('SSD',i),'CapacityBytes':3840755982336,'MediaType':'SSD','Protocol':'NVMe'} for i in (1,2)]
    drives[1]['Status']={'State':'Enabled','Health':'Warning'}
    group(system_uri+'/Storage/1/Drives',drives)
    group(system_uri+'/Storage',[{'Id':'1','Name':'Storage 1','Drives':[{'@odata.id':d['@odata.id']} for d in drives]}])
    group(system_uri+'/EthernetInterfaces',[{'Id':'NIC1','Name':'Host NIC 1','MACAddress':'02:00:00:00:02:%02X'%n,'SpeedMbps':10000,'LinkStatus':'LinkUp'}])
    group('/redfish/v1/Chassis/Board/NetworkAdapters',[{'Id':'OCP','Name':'OCP adapter','Manufacturer':'Lab Networks','Model':'LN-25G','SerialNumber':serial('NIC',1)}])
    group('/redfish/v1/Chassis/Board/PCIeDevices',[{'Id':'GPU1','Name':'Accelerator 1','Manufacturer':'Lab Silicon','Model':'Lab GPU','SerialNumber':serial('GPU',1),'DeviceType':'SingleFunction'}])
    supplies=[{'Id':f'PSU{i}','Name':f'Power supply {i}','Manufacturer':'Lab Power','Model':'LP-1600','SerialNumber':serial('PSU',i),'PowerCapacityWatts':1600} for i in (1,2)]
    if n==2:
        group(board+'/PowerSubsystem/PowerSupplies',supplies)
        out[board+'/PowerSubsystem']={'PowerSupplies':{'@odata.id':board+'/PowerSubsystem/PowerSupplies'}}
    else:out[board+'/Power']={'PowerSupplies':[dict(s,**{'@odata.id':f'{board}/Power#/PowerSupplies/{i}','Status':{'State':'Enabled','Health':'OK'}}) for i,s in enumerate(supplies)]}
    return out
def console_links(n,parent):
    """遠端功能：第 1 台在 Manager，第 2 台在 System 且沒有標準插入動作，第 3 台停用主控台並拒絕讀取媒體，第 4 台起不提供。"""
    if n>3 or parent!=(system_uri if n==2 else manager_uri):return {}
    serial={'ServiceEnabled':n!=3,'MaxConcurrentSessions':1,'ConnectTypesSupported':['SSH','IPMI']}
    if n==2:serial={'MaxConcurrentSessions':1,'SSH':{'ServiceEnabled':True,'Port':2200},'IPMI':{'ServiceEnabled':False,'Port':623}}
    return {'SerialConsole':serial,'GraphicalConsole':{'ServiceEnabled':n!=3,'MaxConcurrentSessions':2,'ConnectTypesSupported':['KVMIP']},'VirtualMedia':{'@odata.id':parent+'/VirtualMedia'}}
def hardware_links(n,parent):
    """資源底下第一層的連結。"""
    found={}
    for path in hardware(n):
        rest=path[len(parent)+1:] if path.startswith(parent+'/') else ''
        if rest and '/' not in rest:found[rest]={'@odata.id':path}
    return found
manager_uri='/redfish/v1/Managers/BMC'
boot_uri=system_uri+'/SD'
reset_uri=system_uri+'/Actions/ComputerSystem.Reset'
bmc_uri=manager_uri+'/Actions/Manager.Reset'
def capabilities(server):
    values=['On','GracefulShutdown','GracefulRestart','ForceOff','ForceRestart','PowerCycle','Nmi']
    if (server.server_port-cfg['base'])%2==0:
        values=['On','GracefulShutdown','GracefulRestart']
    return values

def options(*names):return {'Value':[{'ValueName':name,'ValueDisplayName':f'Shown {name}'} for name in names]}
mixed_values={'Level':3,'Switch':False,'FlagText':'false','NumberText':'3','NoType':'B','NoTypeNumber':5,'Marks':'x8 (Gen5): 50%','Named':False,
    'Bare':0,'Blank':'','Strange':3.5,'Alone':True,'Wide':'\u6a5f'}
mixed_rules={'Level':{'Type':'Enumeration',**options('0','3','6')},'Switch':{'Type':'Enumeration',**options(True,False)},
    'FlagText':{'Type':'Boolean'},'NumberText':{'Type':'Integer','LowerBound':0,'UpperBound':9},'NoType':options('A','B'),
    'NoTypeNumber':{'LowerBound':1,'UpperBound':9},'Marks':{'Type':'Enumeration',**options('x8 (Gen5): 50%','Off')},
    'Named':{'Type':'Enumeration',**options('Legacy','UEFI')},'Bare':{'Type':'Enumeration'},'Blank':{'Type':'Enumeration',**options('A','B')},
    'Strange':{'Type':'Integer','LowerBound':1,'UpperBound':9},'Alone':{},'Wide':{'Type':'Enumeration',**options('\u6a5f')}}

def bmc_resets(server):
    """第 2 台的 BMC 只提供強制重新啟動。"""
    return ['ForceRestart'] if server.server_port-cfg['base']==2 else ['GracefulRestart']

media_uri=manager_uri+'/VirtualMedia/1'
images08={'https://media.invalid/rescue.iso','https://media.invalid/boot.img'}

class Console08(http.server.BaseHTTPRequestHandler):
    # Static loopback demo only. No Redfish session, network requests or host input.
    def log_message(self,*args): pass
    def do_GET(self):
        if self.path not in ('/1','/2'):return self.send_error(404)
        page="""<!doctype html><meta charset=utf-8><title>Lab console</title>
        <body style="background:#0a1525;color:#51dfcd;font:20px monospace;padding:6vw">
        <h1>Lab BMC 0%s / HTML5 console</h1><p>Simulation only. Input stays in this tab.</p>
        <canvas width="800" height="300" style="background:#122437;max-width:100%%"></canvas>
        <script>const c=document.querySelector('canvas'),g=c.getContext('2d');
        g.font='22px monospace';g.fillStyle='#efffff';
        function show(t){g.clearRect(0,0,800,300);g.fillText('Lab POST   /   Memory OK',32,55);g.fillText(t,32,122)}
        show('Press a key or click here');onkeydown=e=>show('Key: '+e.key);c.onclick=e=>show('Pointer: '+e.offsetX+', '+e.offsetY)</script>"""%self.path[1:]
        self.send_response(200)
        self.send_header('Content-Type','text/html; charset=utf-8')
        self.send_header('Cache-Control','no-store')
        self.send_header('Content-Security-Policy',"default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; frame-ancestors 'none'")
        self.end_headers()
        self.wfile.write(page.encode())

class Service(http.server.BaseHTTPRequestHandler):
    def remote08(self):
        return self.server.server_port-cfg['base'] in (1,2)
    def allowed08(self):
        a=self.server.config['accounts']['1']
        return self.remote08() and a['Enabled'] and not a['Locked'] and a['RoleId']=='Administrator'

    def led(self):
        return self.server.led or ('Lit' if self.server.power=='On' else 'Off')
    def respond(self,obj,etag=None):
        data=json.dumps(obj).encode()
        self.send_response(200)
        self.send_header('Content-Type','application/json')
        self.send_header('Content-Length',str(len(data)))
        if etag: self.send_header('ETag',etag)
        self.end_headers()
        self.wfile.write(data)

    def parse_request(self):
        """模擬 BMC 更新後重新啟動：期間直接斷線，之後換成新版本並清除登入。"""
        if not super().parse_request():return False
        task=getattr(self.server,'task',None)
        if task and task['reboot'] and time.monotonic()>=task['reboot']:
            with self.server.config['lock']:
                if not task['applied']:
                    task['applied']=True
                    if task['case']!='stale':self.server.config['BMC']=task['version']
                    if task['case'] not in ('keep','stale'):
                        for token in [k for k,v in sessions.items() if v[0]==self.server.server_port]:del sessions[token]
            if time.monotonic()<task['reboot']+task['length']:
                self.close_connection=True
                return False
            self.server.task=None
        return True
    def upload_firmware(self):
        """接收標準的 multipart 更新。工作目錄的 install.txt 可指定下一次的結果。"""
        if not self.session():return self.send_error(401)
        flag=Path('install.txt')
        case=flag.read_text() if flag.exists() else ''
        if case:flag.unlink()
        size=int(self.headers.get('Content-Length',0))
        kind,_,boundary=self.headers.get('Content-Type','').partition('; boundary=')
        if kind!='multipart/form-data' or not boundary or not 0<size<=134217728 or self.headers.get('Expect'):return self.send_error(400)
        if case=='drop':
            self.rfile.read(size//2)
            audit(f'install {self.server.server_port} dropped')
            self.close_connection=True
            return
        body=b''
        while len(body)<size:
            block=self.rfile.read(min(1<<20,size-len(body)))
            if not block:
                audit(f'install {self.server.server_port} incomplete')
                self.close_connection=True
                return
            body+=block
        mark=b'--'+boundary.encode()
        parts={}
        for piece in body.split(mark)[1:-1]:
            head,_,data=piece[2:-2].partition(b'\r\n\r\n')
            parts[re.search(rb'name="([^"]+)"',head)[1].decode()]=(head,data)
        if not body.endswith(mark+b'--\r\n') or list(parts)!=['UpdateParameters','UpdateFile'] or b'filename="' not in parts['UpdateFile'][0]:return self.send_error(400)
        target='/redfish/v1/UpdateService/FirmwareInventory/BMC'
        image=parts['UpdateFile'][1]
        version=re.match(rb'LAB-BMC-(\d+\.\d+\.\d+)',image)
        if json.loads(parts['UpdateParameters'][1])!={'Targets':[target]}:return self.send_error(400)
        import hashlib
        audit(f'install {self.server.server_port} {hashlib.sha256(image).hexdigest()[:12]} {len(image)}')
        if case=='busy':return self.denied(503,'ServiceTemporarilyUnavailable')
        if case=='reject' or not version:return self.denied(400,'ImageNotSupported')
        length=0.8 if os.getenv('BMC_SIM_AUDIT') else 6
        self.server.task={'start':time.monotonic(),'length':length,'version':version[1].decode(),'case':case,'reboot':0,'applied':False}
        data=json.dumps(self.task_state()).encode()
        self.send_response(202)
        self.send_header('Content-Type','application/json')
        self.send_header('Location',f'https://{host}:{self.server.server_port}/redfish/v1/TaskService/TaskMonitors/1')
        self.send_header('Content-Length',str(len(data)))
        self.end_headers()
        self.wfile.write(data)
    def task_state(self):
        task=self.server.task
        passed=(time.monotonic()-task['start'])/task['length']
        state='New' if passed<0.1 else 'Running' if passed<1 else 'Completed'
        out={'@odata.id':'/redfish/v1/TaskService/Tasks/1','Id':'1','TaskState':state,'TaskStatus':'OK','PercentComplete':min(100,int(passed*100))}
        if task['case']=='failed' and passed>0.5:
            out.update(TaskState='Exception',TaskStatus='Critical',Messages=[{'MessageId':'Update.1.0.VerificationFailed'}])
        elif state=='Completed' and not task['reboot']:task['reboot']=time.monotonic()+0.2
        return out
    def fixed_slots(self):
        return self.server.server_port-cfg['base'] in cfg.get('fixed_slots',[])
    def account_problem(self,payload,used):
        if set(payload)!={'UserName','Password','RoleId','Enabled'} or payload['Enabled'] is not True:return 'PropertyUnknown'
        if not payload['UserName'] or payload['UserName'] in used:return 'ResourceAlreadyExists'
        if payload['RoleId'] not in roles:return 'PropertyValueNotInList'
        # 部分 BMC 另有複雜度要求，未公布在 AccountService。
        if not 8<=len(payload['Password'])<=20 or not re.search(r'\d',payload['Password']):return 'PropertyValueFormatError'
        return ''
    def create_account(self):
        if not self.session():return self.send_error(401)
        size=int(self.headers.get('Content-Length',0))
        if not 0<size<1024:return self.send_error(400)
        payload=json.loads(self.rfile.read(size))
        if self.fixed_slots():return self.denied(405,'OperationNotAllowed')
        state=self.server.config
        with state['lock']:
            items=state['accounts']
            problem=self.account_problem(payload,[a['UserName'] for a in items.values()])
            # 部分 BMC 會在訊息中附上原值，用戶端不可記錄。
            if problem:return self.denied(400,problem,[payload['Password'],'Password'] if problem=='PropertyValueFormatError' else None)
            key=str(max(map(int,items))+1)
            items[key]={'UserName':payload['UserName'],'Enabled':True,'Locked':False,'RoleId':payload['RoleId']}
            if payload['UserName']=='adjusted':items[key]['RoleId']='ReadOnly'
            state['rev']+=1
            audit(f'account {self.server.server_port} add '+payload['UserName'])
        if payload['UserName']=='lostreply':
            # 已生效但沒有收到回應。
            self.close_connection=True
            return
        self.send_response(201)
        self.send_header('Location',self.path+'/'+key)
        self.send_header('Content-Length','0')
        self.end_headers()
    def change_bios_password(self):
        """標準的 BIOS 密碼動作。錯誤回覆附上原值，用來確認管理程式不會記錄。"""
        if not self.session():return self.send_error(401)
        n=int(self.headers.get('Content-Length',0))
        if not 0<n<1024:return self.send_error(400)
        payload=json.loads(self.rfile.read(n))
        state=self.server.config
        with state['lock']:
            if set(payload)!={'PasswordName','OldPassword','NewPassword'} or payload['PasswordName']!='SetupPassword':return self.send_error(400)
            if payload['OldPassword']!=state.get('bios_password',''):
                return self.denied(400,'ActionParameterValueError',[payload['OldPassword'],'OldPassword'])
            if not 3<=len(payload['NewPassword'])<=20:return self.denied(400,'PropertyValueFormatError',[payload['NewPassword'],'NewPassword'])
            state['bios_password']=payload['NewPassword']
            audit('bios password %d'%self.server.server_port)
        self.send_response(204)
        self.end_headers()
    def do_POST(self):
        if self.path==account_uri:return self.create_account()
        if self.path==system_uri+'/Bios/Actions/Bios.ChangePassword' and self.server.server_port-cfg['base'] in (1,2):return self.change_bios_password()
        if self.path=='/redfish/v1/UpdateService/upload':return self.upload_firmware()
        if self.path.startswith(media_uri+'/Actions/VirtualMedia.'):
            if not self.session() or not self.allowed08():return self.send_error(403)
            n=int(self.headers.get('Content-Length',0))
            if not 0<n<512:return self.send_error(400)
            payload=json.loads(self.rfile.read(n))
            state=self.server.config
            with state['lock']:
                if self.headers.get('If-Match')!='"%d"'%state['rev']:return self.send_error(412)
                op=self.path.split('.')[-1]
                if op=='InsertMedia' and not state['image'] and payload.get('Image') in images08 and payload.get('WriteProtected') is True:
                    state['image']=payload['Image']
                elif op=='EjectMedia' and state['image'] and payload=={}:
                    state['image']=''
                else:return self.send_error(400)
                state['rev']+=1
                audit('media '+op)
            return self.respond({})
        if self.path=='/redfish/v1/UpdateService/LabPush':
            if not self.session():return self.send_error(401)
            size=int(self.headers.get('Content-Length',0))
            if not 0<size<=1024:return self.send_error(400)
            data=json.loads(self.rfile.read(size))
            kind=data.get('Component')
            if kind not in images or data.get('Image')!=images[kind][0].hex():return self.send_error(400)
            audit(f'firmware {self.server.server_port} {kind}')
            if self.server.server_port==cfg['base']+3:return self.send_error(503)
            with self.server.config['lock']:
                if self.server.config[kind]==images[kind][1]:return self.send_error(409)
                self.server.config[kind]=images[kind][1]
            return self.respond({'TaskState':'Completed'})
        if self.path=='/test-event' and os.getenv('BMC_SIM_AUDIT'):
            payload=json.loads(self.rfile.read(min(2048,int(self.headers.get('Content-Length',0)))))
            if payload.get('severity')=='Critical' and not self.headers.get('X-Auth-Token'):
                audit('test-webhook')
                return self.respond({})
            return self.send_error(400)
        if self.path in (reset_uri,bmc_uri):
            if not self.session(): return self.send_error(401)
            n=int(self.headers.get('Content-Length','0'))
            if not 0<n<200: return self.send_error(400)
            kind=json.loads(self.rfile.read(n)).get('ResetType')
            bmc=self.path==bmc_uri
            if cfg.get('sensor_cases') and self.server.server_port==cfg['base']+5:return self.denied(400,'ActionParameterNotSupported')
            if kind not in (bmc_resets(self.server) if bmc else capabilities(self.server)):
                return self.send_error(400)
            audit(f'power {self.server.server_port} {kind} {bmc}')
            stamp=datetime.datetime.now(datetime.timezone.utc).isoformat()
            if bmc: self.server.bmc_reset=stamp
            elif kind in ('ForceOff','GracefulShutdown'): self.server.power='Off'
            elif kind!='Nmi':
                self.server.power='On'
                self.server.host_reset=stamp
                with self.server.config['lock']:
                    self.server.config['boot']=''
                    self.server.config['rev']+=1
            self.send_response(204)
            self.end_headers()
            return
        if self.path != path:
            return self.send_error(404)
        audit('login')
        flag=Path('deny.txt')
        if cfg.get('sensor_cases') and flag.exists() and flag.read_text()=='login':
            flag.unlink()
            return self.denied(403,'InsufficientPrivilege')
        if cfg.get('sensor_cases') and flag.exists() and flag.read_text() in ('login:busy','login:slow'):
            slow=flag.read_text()=='login:slow'
            flag.unlink()
            if slow:time.sleep(7)
            return self.denied(503,'ServiceTemporarilyUnavailable')
        size=int(self.headers.get('Content-Length','0'))
        if not 0<size<4096:
            return self.send_error(400)
        auth=json.loads(self.rfile.read(size))
        if auth != {'UserName':'operator','Password':lab_code}:
            return self.send_error(401)
        token=secrets.token_hex(24)
        uri=path+'/'+uuid.uuid4().hex
        sessions[token]=(self.server.server_port,uri,time.monotonic()+3600)
        self.send_response(201)
        self.send_header('Content-Length','0')
        self.send_header('Location',uri)
        self.send_header('X-Auth-Token',token)
        self.end_headers()
    def session(self):
        s=sessions.get(self.headers.get('X-Auth-Token'))
        if s and s[0]==self.server.server_port and time.monotonic()<s[2]:
            sessions[self.headers['X-Auth-Token']]=(s[0],s[1],time.monotonic()+3600)
            return s
        return None
    def do_DELETE(self):
        s=self.session()
        if s and self.path.startswith(account_uri+'/'):
            if self.fixed_slots():return self.denied(405,'OperationNotAllowed')
            state=self.server.config
            with state['lock']:
                key=self.path.split('/')[-1]
                record=state['accounts'].get(key)
                if not record:return self.send_error(404)
                if record['UserName'] in ('operator','keeper'):return self.denied(403,'InsufficientPrivilege')
                # 模擬 ETag 隨時間變動的 BMC，第一次刪除時已過期。
                if not state.get('aged'):
                    state['aged']=True
                    state['rev']+=1
                if self.headers.get('If-Match')!='"%d"'%state['rev']:return self.send_error(412)
                del state['accounts'][key]
                state['rev']+=1
                audit(f'account {self.server.server_port} delete '+record['UserName'])
            self.send_response(204)
            return self.end_headers()
        if not s or self.path!=s[1]:
            return self.send_error(403)
        del sessions[self.headers['X-Auth-Token']]
        audit('logout')
        self.send_response(204)
        self.end_headers()
    def denied(self,code,message,args=None):
        info={'MessageId':'Base.1.5.'+message}
        if args:info['MessageArgs']=args
        data=json.dumps({'error':{'code':'Base.1.5.GeneralError','@Message.ExtendedInfo':[info]}}).encode()
        self.send_response(code)
        self.send_header('Content-Length',str(len(data)))
        self.end_headers()
        self.wfile.write(data)
    def deny_case(self):
        """感測器回歸情境。由工作目錄的 deny.txt 決定如何拒絕下一次 CPU 讀取。"""
        flag=Path('deny.txt')
        if not self.path.endswith('/Sensors/CPU') or not flag.exists():return False
        mode=flag.read_text()
        if mode!='always':flag.unlink()
        # session:X 表示登入失效後，下一次登入再依 X 的情境回應。
        if mode.startswith('session'):
            del sessions[self.headers['X-Auth-Token']]
            if mode!='session':flag.write_text(mode[8:])
        # blocked:N 表示接下來 N 次查詢登入狀態也回 403，之後恢復。
        if mode.startswith('blocked:'):
            self.server.blocked=int(mode[8:])
            self.denied(403,'InsufficientPrivilege')
        elif mode=='busy':self.denied(503,'ServiceTemporarilyUnavailable')
        elif mode=='always':self.denied(403,'InsufficientPrivilege')
        else:self.denied(401,'NoValidSession')
        return True
    def paged_log(self,entries):
        """每頁 50 筆，由舊到新。第一頁每讀一次就多一筆，第四次起日誌已清除。"""
        skip=int(self.path.partition('$skip=')[2] or 0)
        if not skip:self.server.log_reads=getattr(self.server,'log_reads',0)+1
        total=319+self.server.log_reads if self.server.log_reads<4 else 60
        rows=[{'Id':str(i),'Created':'2026-01-01T00:00:00Z','Severity':'OK','Message':f'Entry {i}'+(' '+'long '*60+'end' if i==1 else '')} for i in range(skip+1,min(skip+50,total)+1)]
        page={'Members':rows,'Members@odata.count':total}
        if skip+50<total:page['Members@odata.nextLink']=f'{entries}?$skip={skip+50}'
        return self.respond(page)
    def event_feed(self):
        if not self.session(): return self.send_error(401)
        if cfg.get('sensor_cases') and '/SEL/Entries' in self.path:return self.paged_log(self.path.partition('?')[0])
        svc='/redfish/v1/EventService'
        logs='/redfish/v1/Managers/BMC/LogServices'
        stream=svc+'/SSE'
        if self.path==svc:
            data={'ServiceEnabled':True,'ServerSentEventUri':stream}
        elif self.path==logs:
            data={'Members':[{'@odata.id':logs+'/SEL'}]}
        elif self.path==logs+'/SEL':
            data={'Entries':{'@odata.id':logs+'/SEL/Entries'}}
        elif self.path in (stream,logs+'/SEL/Entries'):
            tick=getattr(self.server,'event_tick',0)
            base=getattr(self.server,'event_base',int(time.time())-3)
            self.server.event_base=base
            def event(n):
                stamp=datetime.datetime.fromtimestamp(base+n,datetime.timezone.utc).isoformat()
                return {'EventId':str(n),'Id':str(n),'Created':stamp,'EventTimestamp':stamp,
                        'Severity':'OK' if n==3 else 'Critical',
                        'OriginOfCondition':{'@odata.id':'/redfish/v1/Chassis/Board/Sensors/Fan'},
                        'Message':'Fan speed restored' if n==3 else 'Fan speed below threshold'}
            if self.path==stream:
                self.server.event_tick=tick+1
                if tick:
                    return self.send_error(503)
                payload=('data: '+json.dumps({'Events':[event(1)]})+'\r\n\r\n').encode()
                self.send_response(200)
                self.send_header('Content-Type','text/event-stream')
                self.send_header('Content-Length',str(len(payload)))
                self.end_headers()
                self.wfile.write(payload)
                self.close_connection=True
                return
            data={'Members':[event(i) for i in range(1,4 if tick>=2 else 2)]}
        else:
            return self.send_error(404)
        body=json.dumps(data).encode()
        self.send_response(200)
        self.send_header('Content-Type','application/json')
        self.send_header('Content-Length',str(len(body)))
        self.end_headers()
        self.wfile.write(body)
    def update_case(self):
        return cfg.get('update_cases',{}).get(str(self.server.server_port-cfg['base']),'')
    def bios_case(self,bios,registry):
        """BIOS 讀取回歸情境：2 為非標準位置與大型說明檔，3 沒有說明資料，5 沒有設定值，1 可由 deny.txt 改為授權不足。"""
        n=self.server.server_port-cfg['base']
        flag=Path('deny.txt')
        if n==1 and self.path==bios and flag.exists() and flag.read_text()=='moved':
            flag.unlink()
            return {'Attributes':{'BootMode':'UEFI'},'AttributeRegistry':'LabBios','@Redfish.Settings':{'SettingsObject':{'@odata.id':bios+'/Elsewhere'}}}
        if n==1 and self.path==bios and flag.exists() and flag.read_text()=='license':
            flag.unlink()
            return 403
        if n==5 and self.path==bios:return {'Attributes':{},'AttributeRegistry':'LabBios'}
        if n==3 and self.path==bios:return {'Attributes':{'BootMode':'UEFI','Retry':3,'AdminPassword':'hidden-value'}}
        if n!=2:return None
        if Path('mixed.txt').exists():
            if self.path==bios:return {'Attributes':mixed_values,'AttributeRegistry':'Mixed','@Redfish.Settings':{'SettingsObject':{'@odata.id':bios+'/SD'}}}
            if self.path==bios+'/SD':return {'Attributes':{key:v for key,v in self.server.config['pending'].items() if key in mixed_values}}
            if self.path==registry+'/Mixed':return {'RegistryEntries':{'Attributes':[{'AttributeName':key,'ReadOnly':False,**rule} for key,rule in mixed_rules.items()]}}
        values={'ACPI001':'ACPI001Enabled','Retry':3,'Quiet':True,'Secret':'hidden-value','Loose':4,'Note':'Memo','Fixed':False,'Plain':'A','Tag':'TAG-1','Code':'AB12','Odd':'x','UserPassword':'hidden-value','Internal':'x','Extra':'Raw'}
        file=registry+'/LabRegistry.1.0.0.json'
        if self.path==bios:return {'Attributes':values,'AttributeRegistry':'LabRegistry','@Redfish.Settings':{'SettingsObject':{'@odata.id':bios+'/SD'}}}
        if self.path==bios+'/SD':
            # 第一次讀回仍是舊值，用來確認會稍候再讀。
            late=self.server.config.pop('bios_late',None)
            return {'Attributes':{'ACPI001':late or self.server.config['pending'].get('ACPI001','ACPI001Enabled'),
                **{key:self.server.config['pending'].get(key,values[key]) for key in ('Retry','Quiet','Tag','Code')}}}
        if self.path==registry:return {'Members':[{'@odata.id':registry+'/Base.1.5.0'},{'@odata.id':file}]}
        if self.path==file:return {'Id':'LabRegistry','Location':[{'Language':'zh','Uri':registry+'/missing'},{'Language':'en-US','Uri':file+'/en'}]}
        if self.path==file+'/en':
            choice={'AttributeName':'ACPI001','DisplayName':'ACPI Sleep State','Type':'Enumeration','ReadOnly':False,'HelpText':'long '*160000,
                'Value':[{'ValueName':'ACPI001'+v,'ValueDisplayName':v} for v in ('Enabled','Disabled')]}
            return {'RegistryEntries':{'Attributes':[choice,{'AttributeName':'Retry','DisplayName':'Retry Count','Type':'Integer','ReadOnly':False,'LowerBound':1,'UpperBound':9,'ScalarIncrement':2},
                {'AttributeName':'Quiet','DisplayName':'Quiet Boot','Type':'Boolean','ReadOnly':False},
                {'AttributeName':'Secret','DisplayName':'Setup Password','Type':'Password'},{'AttributeName':'Loose','Type':'Integer','ReadOnly':False},{'AttributeName':'Note','Type':'String','ReadOnly':False},
                {'AttributeName':'Fixed','Type':'Boolean','ReadOnly':True},{'AttributeName':'Plain','Type':'Enumeration','Value':[{'ValueName':'A'},{'ValueName':'B'}]},
                {'AttributeName':'Tag','Type':'String','ReadOnly':False,'MinLength':0,'MaxLength':16},
                {'AttributeName':'Code','Type':'String','ReadOnly':False,'MinLength':3,'MaxLength':200,'ValueExpression':'^[A-Z]{2}[0-9]+$'},
                {'AttributeName':'Odd','Type':'String','ReadOnly':False,'MaxLength':16,'ValueExpression':'(a+)+'},
                {'AttributeName':'UserPassword','Type':'String','ReadOnly':False,'MaxLength':16},
                {'AttributeName':'Internal','Type':'String','Hidden':True},{'AttributeName':'Absent','Type':'String'}]}}
    def config_resource(self):
        state=self.server.config
        bios=system_uri+'/Bios'
        if cfg.get('sensor_cases'):
            found=self.bios_case(bios,'/redfish/v1/Registries')
            if found is not None:return found
        net=manager_uri+'/EthernetInterfaces'
        if self.path==manager_uri+'/NetworkProtocol':
            return {'Id':'NetworkProtocol','SSH':{'ProtocolEnabled':True,'Port':22},'IPMI':{'ProtocolEnabled':self.server.server_port-cfg['base']==1,'Port':623},'NTP':{'ProtocolEnabled':self.server.config['ntp'],'NTPServers':self.server.config['servers'],'Port':123}}
        accounts='/redfish/v1/AccountService/Accounts'
        registry='/redfish/v1/Registries'
        def members(items):
            return {'Members':[{'@odata.id':self.path+'/'+key} for key in items]}
        if self.path==bios:
            return {'Attributes':{'BootMode':'UEFI','HyperThreading':'Enabled','SerialConsole':'Disabled','AssetTag':'LAB-001'},
                    'AttributeRegistry':'LabBios','@Redfish.Settings':{'SettingsObject':{'@odata.id':bios+'/Settings'}},
                    'Actions':{'#Bios.ChangePassword':{'target':bios+'/Actions/Bios.ChangePassword','PasswordName@Redfish.AllowableValues':['SetupPassword']}}}
        if self.path==bios+'/Settings': return {'Attributes':state['pending']}
        if self.path==registry: return members(['LabBios'])
        if self.path==registry+'/LabBios':
            return {'Id':'LabBios','Location':[{'Language':'en','Uri':registry+'/LabBios/en'}]}
        if self.path==registry+'/LabBios/en':
            return {'RegistryEntries':{'Attributes':[{'AttributeName':key,'Type':'Enumeration','ReadOnly':False,
                'Value':[{'ValueName':v} for v in vals]} for key,vals in
                [('BootMode',['UEFI','Legacy']),('HyperThreading',['Enabled','Disabled']),('SerialConsole',['Enabled','Disabled'])]]+
                [{'AttributeName':'AssetTag','DisplayName':'Asset Tag','Type':'String','ReadOnly':False,'MinLength':0,'MaxLength':32},
                 {'AttributeName':'SetupPassword','DisplayName':'Setup Password','Type':'Password','MinLength':3,'MaxLength':20}]}}
        if self.path==net: return members(['eth0'])
        if self.path==net+'/eth0':
            return {'HostName':state['hostname'],'MACAddress':'02:00:00:00:01:%02x'%(self.server.server_port%256),
                    'DHCPv4':{'DHCPEnabled':False},'IPv4Addresses':[{'Address':state['ip']}],'IPv4StaticAddresses':[{'Address':state['ip'],'SubnetMask':'255.0.0.0','Gateway':'0.0.0.0'}]}
        if self.path=='/redfish/v1/AccountService': return {'Id':'AccountService','MinPasswordLength':8,'MaxPasswordLength':20,
            'Accounts':{'@odata.id':accounts},'Roles':{'@odata.id':self.path+'/Roles'}}
        if self.path=='/redfish/v1/AccountService/Roles': return members(roles)
        if self.path==accounts: return members(state['accounts'])
        if self.path.startswith(accounts+'/'): return state['accounts'].get(self.path.split('/')[-1])
    def do_PATCH(self):
        if not self.session(): return self.send_error(401)
        state=self.server.config
        size=int(self.headers.get('Content-Length','0'))
        if not 0<size<1024: return self.send_error(400)
        payload=json.loads(self.rfile.read(size))
        with state['lock']:
            # 模擬 ETag 隨時間變動的 BMC，第一次寫入時已過期。
            if self.path==manager_uri and not state.get('ticked'):
                state['ticked']=True
                state['rev']+=1
            if self.headers.get('If-Match')!='"%d"'%state['rev']: return self.send_error(412)
            if cfg.get('sensor_cases') and self.path=='/redfish/v1/Chassis/Board':
                # 只有第 3 台的機箱可以寫入閃爍，並反映到主機。
                if self.server.server_port!=cfg['base']+3 or payload!={'IndicatorLED':'Blinking'}:return self.send_error(405)
                self.server.led='Blinking'
                state['rev']+=1
                audit(f'chassis led {self.server.server_port} Blinking')
                self.send_response(204)
                return self.end_headers()
            if self.path==system_uri and {'IndicatorLED','LocationIndicatorActive'}&set(payload):
                index=self.server.server_port-cfg['base'] if cfg.get('sensor_cases') else 0
                # 感測器回歸情境：第 2 台接受但不生效，第 5 台使用新版欄位。
                # 第 3 台拒絕關閉，閃爍回傳伺服器錯誤，亮起已生效但中斷連線。
                value=payload.get('IndicatorLED')
                if index==3 and value=='Off':return self.send_error(405)
                if index==3 and value=='Blinking':
                    data=json.dumps({'error':{'code':'Base.1.5.GeneralError','@Message.ExtendedInfo':[{'MessageId':'Base.1.5.InternalError'}]}}).encode()
                    self.send_response(500)
                    self.send_header('Content-Length',str(len(data)))
                    self.end_headers()
                    return self.wfile.write(data)
                if index==3:
                    self.server.led=value
                    self.close_connection=True
                    return
                if index==5:
                    if set(payload)!={'LocationIndicatorActive'} or type(payload['LocationIndicatorActive']) is not bool:return self.send_error(400)
                    value='Lit' if payload['LocationIndicatorActive'] else 'Off'
                elif set(payload)!={'IndicatorLED'} or value not in ('Lit','Blinking','Off'):return self.send_error(400)
                if index!=2:self.server.led=value
                state['rev']+=1
                audit(f'led {self.server.server_port} {value}')
                self.send_response(204)
                return self.end_headers()
            if self.path==boot_uri and self.server.server_port-cfg['base']==3:
                # 第一次寫入時 ETag 已過期。Hdd 拒絕，Cd 接受但不生效。
                if not state.get('booted'):
                    state['booted']=True;state['rev']+=1
                    return self.send_error(412)
                boot=payload.get('Boot',{})
                if boot.get('BootSourceOverrideTarget')=='Hdd':return self.denied(400,'PropertyValueNotInList')
                if boot.get('BootSourceOverrideTarget')!='Cd':state['boot']=boot.get('BootSourceOverrideTarget','')
            elif self.path==system_uri and payload=={'Boot':{'BootSourceOverrideEnabled':'Disabled'}}:
                if not self.allowed08():return self.send_error(403)
                state['boot']=''
            elif self.path==system_uri:
                if not self.allowed08():return self.send_error(403)
                target=payload.get('Boot',{}).get('BootSourceOverrideTarget')
                if target not in ('Cd','Usb','Pxe') or payload!={'Boot':{'BootSourceOverrideTarget':target,'BootSourceOverrideEnabled':'Once'}}:return self.send_error(400)
                state['boot']=target
            elif cfg.get('sensor_cases') and self.path==system_uri+'/Bios/SD' and self.server.server_port==cfg['base']+2:
                if set(payload)!={'Attributes'} or len(payload['Attributes'])!=1:return self.send_error(400)
                key,value=next(iter(payload['Attributes'].items()))
                # 型別不符時拒絕，數字和布林值不能以文字送出。
                kind={'ACPI001':str,'Retry':int,'Quiet':bool,'Tag':str,'Code':str,'UserPassword':str}.get(key)
                if Path('mixed.txt').exists():kind=type(mixed_values.get(key))
                if type(value) is not kind:return self.denied(400,'PropertyValueTypeError')
                flag=Path('deny.txt')
                if flag.exists() and flag.read_text()=='value':
                    flag.unlink()
                    return self.denied(400,'PropertyValueNotInList')
                if key=='ACPI001':state['bios_late']=state['pending'].get(key,'ACPI001Enabled')
                state['pending'][key]=value
            elif self.path==system_uri+'/Bios/Settings':
                key,value=next(iter(payload['Attributes'].items()))
                if key=='AssetTag':
                    if type(value) is not str or len(value)>32:return self.send_error(400)
                elif value not in {'BootMode':['UEFI','Legacy'],'HyperThreading':['Enabled','Disabled'],'SerialConsole':['Enabled','Disabled']}.get(key,[]):return self.send_error(400)
                state['pending'][key]=value
            elif self.path==manager_uri+'/EthernetInterfaces/eth0':
                if 'HostName' in payload: state['hostname']=payload['HostName']
                else:
                    addr=payload['IPv4StaticAddresses'][0]['Address']
                    if addr not in (host,'127.0.0.2'):return self.send_error(400)
                    state['ip']=addr
            elif self.path==manager_uri:
                if set(payload)=={'DateTime'}:
                    if state['ntp']:return self.denied(400,'PropertyValueConflict')
                    try:wanted=datetime.datetime.fromisoformat(payload['DateTime'])
                    except ValueError:return self.denied(400,'PropertyValueFormatError')
                    state['ahead']=(wanted-datetime.datetime.now(datetime.timezone.utc)).total_seconds()
                offset=payload.get('DateTimeLocalOffset',state['offset'])
                if set(payload) not in ({'DateTime'},{'DateTimeLocalOffset'}) or not re.fullmatch(r'[+-]\d\d:\d\d',offset):return self.send_error(400)
                if offset=='+05:45':
                    data=json.dumps({'error':{'code':'Base.1.5.GeneralError','@Message.ExtendedInfo':[{'MessageId':'Base.1.5.PropertyValueNotInList'}]}}).encode()
                    self.send_response(400)
                    self.send_header('Content-Length',str(len(data)))
                    self.end_headers()
                    return self.wfile.write(data)
                state['offset']=offset
            elif self.path==manager_uri+'/NetworkProtocol':
                ntp=payload.get('NTP',{})
                if set(payload)!={'NTP'} or len(ntp)!=1:return self.send_error(400)
                if type(ntp.get('ProtocolEnabled')) is bool:
                    state['ntp']=ntp['ProtocolEnabled']
                    if state['ntp']:state['ahead']=0
                elif 'NTPServers' in ntp:
                    # 接受但不生效的情境。
                    if 'ignored.example' not in ntp['NTPServers']:state['servers']=ntp['NTPServers']
                else:return self.send_error(400)
            elif self.path.startswith('/redfish/v1/AccountService/Accounts/'):
                record=self.config_resource()
                if record and self.fixed_slots():
                    # 欄位數量固定：第 4 個保留給 BMC，且一次不能同時停用並清除名稱。
                    if record['UserName']=='operator' or self.path.endswith('/4'):return self.denied(403,'InsufficientPrivilege')
                    if set(payload)=={'UserName'} and payload['UserName']=='' and not record['Enabled']:record['UserName']=''
                    elif set(payload)=={'Enabled'} and type(payload['Enabled']) is bool and record['UserName']:record.update(payload)
                    elif not record['UserName']:
                        problem=self.account_problem(payload,[a['UserName'] for a in state['accounts'].values()])
                        if problem:return self.denied(400,problem)
                        record.update({k:v for k,v in payload.items() if k!='Password'})
                    else:return self.denied(400,'PropertyValueConflict')
                    state['rev']+=1
                    audit(f'account {self.server.server_port} slot '+self.path.split('/')[-1]+' '+','.join(payload))
                    self.send_response(204)
                    return self.end_headers()
                if not record or record['UserName']=='operator' or set(payload)!={'Enabled'} or type(payload['Enabled']) is not bool:return self.send_error(403)
                record.update(payload)
            else:return self.send_error(404)
            state['rev']+=1
            audit('config '+self.path)
        self.send_response(204)
        self.end_headers()
    def boot_state(self):
        boot=self.server.config['boot']
        return {'BootSourceOverrideTarget':boot or 'None','BootSourceOverrideEnabled':'Once' if boot else 'Disabled','BootSourceOverrideMode':'UEFI'}
    def do_GET(self):
        if self.path.startswith(path+'/') and getattr(self.server,'blocked',0):
            self.server.blocked-=1
            return self.denied(403,'InsufficientPrivilege')
        slots=(system_uri if self.server.server_port-cfg['base']==2 else manager_uri)+'/VirtualMedia'
        if self.path in (slots,slots+'/CD1') and self.server.server_port-cfg['base']<4 and not cfg.get('sensor_cases'):
            if not self.session():return self.send_error(401)
            n=self.server.server_port-cfg['base']
            if n==3:return self.denied(403,'InsufficientPrivilege')
            if self.path==slots:return self.respond({'Members':[{'@odata.id':slots+'/CD1'}],'Members@odata.count':1})
            insert={'#VirtualMedia.InsertMedia':{'target':slots+'/CD1/Actions/VirtualMedia.InsertMedia','TransferProtocolType@Redfish.AllowableValues':['HTTPS','NFS']}}
            return self.respond({'Id':'CD1','Name':'Virtual CD','MediaTypes':['CD','DVD'],'Inserted':False,'Actions':insert if n==1 else {}})
        if self.path==boot_uri and self.server.server_port-cfg['base']==3 and not cfg.get('sensor_cases'):
            if not self.session():return self.send_error(401)
            state=self.server.config
            with state['lock']:return self.respond({'Boot':dict(self.boot_state(),**{'BootSourceOverrideTarget@Redfish.AllowableValues':['None','Pxe','Cd','Usb','Hdd','BiosSetup','UefiBootNext']})},'"%d"'%state['rev'])
        if self.path==media_uri:
            if not self.session() or not self.allowed08():return self.send_error(403)
            state=self.server.config
            with state['lock']:
                return self.respond({'Image':state['image'],'Inserted':bool(state['image']),'WriteProtected':True,
                    '@odata.etag':'"%d"'%state['rev'],'Actions':{'#VirtualMedia.'+op:{'target':media_uri+'/Actions/VirtualMedia.'+op} for op in ('InsertMedia','EjectMedia')}})
        if self.path=='/redfish/v1/UpdateService':
            if not self.session():return self.send_error(401)
            case=self.update_case()
            if case=='missing':return self.send_error(404)
            if case=='denied':return self.send_error(403)
            simple={'#UpdateService.SimpleUpdate':{'target':self.path+'/Actions/UpdateService.SimpleUpdate','TransferProtocol@Redfish.AllowableValues':['HTTP','HTTPS']}}
            extra={'ServiceEnabled':case!='disabled','Status':{'State':'Enabled','Health':'OK'},'FirmwareInventory':{'@odata.id':self.path+'/FirmwareInventory'}}
            if case=='vendor':extra['Actions']={'Oem':{'#LabUpdate.Install':{'target':self.path+'/Actions/Oem/LabUpdate.Install'}}}
            elif case=='simple':extra['Actions']=simple
            else:extra.update({'MultipartHttpPushUri':'/redfish/v1/UpdateService/upload','HttpPushUri':'/redfish/v1/UpdateService/push','MaxImageSizeBytes':134217728,'Actions':simple})
            return self.respond({**extra,'LabPush':'/redfish/v1/UpdateService/LabPush',
                'Model':'Other' if self.server.server_port==cfg['base']+4 else 'Lab Controller',
                'BMC':self.server.config['BMC'],'BIOS':self.server.config['BIOS']})
        if self.path=='/redfish/v1/TaskService/Tasks/1':
            if not self.session():return self.send_error(401)
            return self.respond(self.task_state()) if getattr(self.server,'task',None) else self.send_error(404)
        inventory='/redfish/v1/UpdateService/FirmwareInventory'
        if self.path.startswith(inventory):
            if not self.session():return self.send_error(401)
            case=self.update_case()
            # 清單分成兩頁，用來確認會逐頁讀取。
            items={'BMC':('BMC firmware',self.server.config['BMC'],True),'BIOS':('BIOS firmware',self.server.config['BIOS'],True),
                'Bootloader':('BMC boot loader','2024.01',False),'PSU1':('Power supply 1','A03',None)}
            name=self.path[len(inventory)+1:]
            if self.path==inventory:
                return self.respond({'Members':[{'@odata.id':inventory+'/'+k} for k in ('BMC','BIOS')],'Members@odata.count':4,'Members@odata.nextLink':inventory+'?$skip=2'})
            if self.path==inventory+'?$skip=2':
                return self.respond({'Members':[{'@odata.id':inventory+'/'+k} for k in ('Bootloader','PSU1')],'Members@odata.count':4})
            if name not in items:return self.send_error(404)
            if case=='partial' and name=='BIOS':return self.send_error(500)
            title,version,updateable=items[name]
            data={'Id':name,'Name':title,'Version':version}
            if updateable is not None:data['Updateable']=updateable and case!='locked'
            if case=='locked':data['Updateable']=False
            return self.respond(data)
        flag=Path('deny.txt')
        if cfg.get('sensor_cases') and self.path=='/redfish/v1/' and flag.exists() and flag.read_text().startswith('root:'):
            # 服務根短暫拒絕讀取，次數用完後恢復。
            left=int(flag.read_text()[5:])-1
            flag.write_text('root:%d'%left) if left else flag.unlink()
            return self.denied(403,'InsufficientPrivilege')
        if self.path=='/redfish/v1/' and self.server.server_address[0]!=self.server.config['ip']:
            return self.send_error(404)
        resource=self.config_resource()
        if resource is not None:
            if not self.session():return self.send_error(401)
            if resource==403:return self.denied(403,'OemLicenseNotPassed')
            return self.respond(dict(resource,**{'@odata.etag':'"%d"'%self.server.config['rev']}))
        if self.path.startswith(path+'/'):
            found=self.session()
            return self.respond({'Id':self.path.split('/')[-1]}) if found and found[1]==self.path else self.denied(401,'NoValidSession')
        if self.path.startswith(('/redfish/v1/EventService','/redfish/v1/Managers/BMC/LogServices')):
            return self.event_feed()
        n=self.server.server_port-cfg['base']
        found={} if cfg.get('sensor_cases') else hardware(n)
        if self.path in found:
            if not self.session():return self.send_error(401)
            if n==3 and self.path.startswith(system_uri+'/Memory'):return self.denied(403,'InsufficientPrivilege')
            return self.respond(found[self.path])
        if self.path==system_uri+'/ResetActionInfo' and n==2:
            if not self.session(): return self.send_error(401)
            return self.respond({'Id':'ResetActionInfo','Parameters':[{'Name':'ResetType','Required':True,'DataType':'String','AllowableValues':capabilities(self.server)}]})
        if self.path in ('/redfish/v1/Systems',system_uri):
            if not self.session(): return self.send_error(401)
            if self.path==system_uri:
                # 感測器回歸情境的第 4 台不提供電源狀態。
                if cfg.get('sensor_cases') and self.server.server_port==cfg['base']+4: return self.send_error(503)
                state=self.server.config
                with state['lock']:
                    extra={'Boot':{'BootSourceOverrideTarget':state['boot'],'BootSourceOverrideEnabled':'Once' if state['boot'] else 'Disabled',
                        'BootSourceOverrideTarget@Redfish.AllowableValues':['Cd','Usb','Pxe']},'@odata.etag':'"%d"'%state['rev']} if self.remote08() else {}
                # 第 3 台只在待生效設定列出來源，第 4 台沒有列出。
                if n in (3,4) and not cfg.get('sensor_cases'):
                    extra={'Boot':self.boot_state(),'@odata.etag':'"%d"'%state['rev']}
                    if n==3:extra['@Redfish.Settings']={'SettingsObject':{'@odata.id':boot_uri}}
                led={'IndicatorLED':self.led()}
                if cfg.get('sensor_cases') and self.server.server_port==cfg['base']+5:led={'LocationIndicatorActive':self.led()=='Lit'}
                reset={'target':reset_uri,'ResetType@Redfish.AllowableValues':capabilities(self.server)}
                # 第 2 台把可用動作放在 ActionInfo。回歸情境的第 3 台完全沒有列出。
                if n==2:reset={'target':reset_uri,'@Redfish.ActionInfo':system_uri+'/ResetActionInfo'}
                if cfg.get('sensor_cases') and n==3:reset={'target':reset_uri}
                parts={} if cfg.get('sensor_cases') else {**hardware_links(n,system_uri),**console_links(n,system_uri)}
                return self.respond({**extra,**led,**parts,'Manufacturer':'Lab Systems','Model':'Lab Server','UUID':system_id(self.server.server_port-cfg['base']),'BiosVersion':self.server.config['BIOS'],'Bios':{'@odata.id':system_uri+'/Bios'},'PowerState':self.server.power,'LastResetTime':self.server.host_reset,
                    'Actions':{'#ComputerSystem.Reset':reset}},'"%d"'%state['rev'])
            return self.respond({'Members':[{'@odata.id':system_uri}]})
        if self.path.startswith('/redfish/v1/Chassis'):
            if not self.session():
                return self.send_error(401)
            base='/redfish/v1/Chassis'
            uri=base+'/Board'
            sensors=uri+'/Sensors'
            if self.path==base:
                data={'Members':[{'@odata.id':uri}]}
            elif self.path==uri:
                third=cfg.get('sensor_cases') and self.server.server_port==cfg['base']+3
                data={'IndicatorLED':self.led() if third else 'Blinking','Sensors':{'@odata.id':sensors},'@odata.etag':'"%d"'%self.server.config['rev'],**({} if cfg.get('sensor_cases') else hardware_links(n,uri))}
            elif cfg.get('sensor_cases') and self.path.startswith(sensors):
                if self.deny_case():return
                data=sensor_case(self.server.server_port-cfg['base'],self.path,sensors)
                if data is None:
                    return self.send_error(404)
            elif self.path==sensors:
                tick=getattr(self.server,'reading',0)
                self.server.reading=tick+1
                cpu=[53,55,59,63,68,73,81,85,94,91,83,76,66,61,58,54][tick%16]
                w=math.sin(tick*0.45)
                specs=[('CPU','CPU temperature','Cel',cpu,80,90),
                       ('GPU','GPU temperature','Cel',52+11*w,78,88),
                       ('VRM','VRM temperature','Cel',60+6*w,85,98),
                       ('DIMM','DIMM temperature','Cel',39+5*w,65,80),
                       ('V12','12V rail','V',12+0.12*w,11.5,11.1),
                       ('Fan','CPU fan','RPM',round(1450+320*w),850,550),
                       ('Power','System power','W',180+60*w,260,300)]
                members=[]
                for key,name,unit,value,warn,critical in specs:
                    prefix='Lower' if key in ('Fan','V12') else 'Upper'
                    members.append({'@odata.id':sensors+'/'+key,'Id':key,'Name':name,
                      'ReadingUnits':unit,'Reading':round(value,2),
                      'Thresholds':{prefix+'Caution':{'Reading':warn},prefix+'Critical':{'Reading':critical}}})
                data={'Members':members}
            else:
                return self.send_error(404)
            body=json.dumps(data).encode()
            self.send_response(200)
            self.send_header('Content-Type','application/json')
            self.send_header('Content-Length',str(len(body)))
            self.end_headers()
            self.wfile.write(body)
            return
        if self.path.startswith('/redfish/v1/Managers'):
            if not self.session():
                return self.send_error(401)
            url='/redfish/v1/Managers/BMC'
            if self.path=='/redfish/v1/Managers':
                data={'Members':[{'@odata.id':url}]}
            elif self.path==url:
                data={'LastResetTime' :self.server.bmc_reset,'Actions':{} if cfg.get('sensor_cases') and self.server.server_port-cfg['base']==3 else {'#Manager.Reset':{'target':bmc_uri,'ResetType@Redfish.AllowableValues':bmc_resets(self.server)}},'Model':'Lab Controller','ManagerType':'BMC','Name':'Lab Manager','EthernetInterfaces':{'@odata.id':url+'/EthernetInterfaces'},'UUID':manager_id(self.server.server_port-cfg['base']),'FirmwareVersion':self.server.config['BMC'],'Status':{'Health':'OK'}}
                state=self.server.config
                sign=-1 if state['offset'][0]=='-' else 1
                zone=datetime.timezone(sign*datetime.timedelta(hours=int(state['offset'][1:3]),minutes=int(state['offset'][4:])))
                now=datetime.datetime.now(zone)+datetime.timedelta(seconds=state['ahead'])
                data.update({'DateTime':now.isoformat(timespec='seconds'),'DateTimeLocalOffset':state['offset'],'NetworkProtocol':{'@odata.id':url+'/NetworkProtocol'}})
                if not cfg.get('sensor_cases'):data.update(console_links(n,manager_uri))
                if self.remote08():
                    data['Oem']={'Lab':{'ConsolePort':console08.server_port,'Media':media_uri}}
            else:
                return self.send_error(404)
            self.send_response(200)
            self.send_header('ETag','"%d"'%self.server.config['rev'])
            self.send_header('Content-Type','application/json')
            self.send_header('Content-Length',str(len(json.dumps(data).encode())))
            self.end_headers()
            self.wfile.write(json.dumps(data).encode())
            return
        if self.path != '/redfish/v1/':
            return self.send_error(404)
        i = self.server.server_port - cfg['base']
        if os.getenv('BMC_SIM_AUDIT') and i==2 and self.server.server_address[0]=='127.0.0.2':
            i=99  # Deliberate identity mismatch on the test-only second endpoint.
        time.sleep(cfg.get('delay_ms',0)/1000)
        data = {'@odata.type':'#ServiceRoot.v1_15_0.ServiceRoot','@odata.id':self.path,
                'Id':'RootService','EventService':{'@odata.id':'/redfish/v1/EventService'},'UpdateService':{'@odata.id':'/redfish/v1/UpdateService'},'Name':f'Lab BMC {i:02}','UUID':ident(i),
                'Systems':{'@odata.id':'/redfish/v1/Systems'},'Chassis':{'@odata.id':'/redfish/v1/Chassis'},'RedfishVersion':'1.17.0','Managers':{'@odata.id':'/redfish/v1/Managers'}}
        body = json.dumps(data).encode()
        self.send_response(200)
        self.send_header('Content-Type','application/json')
        self.send_header('Content-Length',str(len(body)))
        # 部分廠商以自訂標頭提供製造商與型號。
        for name,value in cfg.get('root_headers',{}).get(str(i),{}).items():
            self.send_header(name,value)
        self.end_headers()
        self.wfile.write(body)
    def log_message(self,*args):
        pass

if __name__ == '__main__':
    certificate()
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain('test.pem','test.key')
    udp = socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
    udp.bind((host,19190))
    console08=Server((host,0),Console08)
    threading.Thread(target=console08.serve_forever,daemon=True).start()
    servers = []
    for i in range(1,cfg['count']+1):
        server = Server((host,cfg['base']+i),Service)
        server.socket = ctx.wrap_socket(server.socket,server_side=True)
        server.power='On'
        server.led=None
        server.bmc_reset=server.host_reset='2026-01-01T00:00:00Z'
        server.config={'image':'','boot':'','BMC':'2.0.1','BIOS':'1.6.0','pending':{},'ip':host,'hostname':'lab-%02d'%i,'rev':1,'offset':'+00:00','ntp':False,'servers':['ntp.example.com',''],'ahead':cfg.get('clock_ahead',{}).get(str(i),0),'lock':threading.Lock(),'accounts':{
            '1':{'UserName':'operator','Enabled':True,'Locked':False,'RoleId':'Administrator'},
            '2':{'UserName':'standby','Enabled':True,'Locked':False,'RoleId':'Administrator'},
            '3':{'UserName':'viewer','Enabled':False,'Locked':False,'RoleId':'ReadOnly'}}}
        if i in cfg.get('fixed_slots',[]):
            for key in ('4','5','6'):server.config['accounts'][key]={'UserName':'','Enabled':False,'Locked':False,'RoleId':'ReadOnly'}
        alias=Server(('127.0.0.2',cfg['base']+i),Service)
        alias.socket=ctx.wrap_socket(alias.socket,server_side=True)
        alias.config=server.config
        alias.power=server.power
        alias.led=None
        alias.bmc_reset=alias.host_reset=server.host_reset
        threading.Thread(target=alias.serve_forever,daemon=True).start()
        servers.append(server)
        threading.Thread(target=server.serve_forever,daemon=True).start()
    print('READY',flush=True)
    while True:
        try:
            packet,addr = udp.recvfrom(4096)
        except ConnectionResetError:
            # Windows 上取消探索後，已關閉的 UDP 接收端可能回報 ICMP。
            continue
        if not packet.startswith(b'M-SEARCH ') or st.encode() not in packet:
            continue
        for i in range(1,len(servers)+1):
            if i not in cfg['ssdp_off']:
                # 標準以 AL 提供服務網址，ssdp_location 模擬改用 LOCATION 的裝置。
                key = 'LOCATION' if i in cfg.get('ssdp_location',[]) else 'AL'
                msg = (f'HTTP/1.1 200 OK\r\nCACHE-CONTROL:max-age=1800\r\nST:{st}\r\nUSN:uuid:{ident(i)}::{st}\r\n'
                       f'{key}:https://{host}:{cfg["base"]+i}/redfish/v1/\r\nEXT:\r\n\r\n')
                udp.sendto(msg.encode(),addr)
