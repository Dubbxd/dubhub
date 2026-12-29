# Genera src/razer.txt a partir del código de OpenRazer: python docs/razer.py <carpeta de openrazer> <archivo de salida>
import re,json,sys
R=sys.argv[1]; out={}
def funcs(src):
    for m in re.finditer(r'^static ssize_t (razer_attr_\w+)\([^)]*\)\n\{\n(.*?)^\}',src,re.S|re.M): yield m[1],m[2]
def pids(h): return {n:int(v,16) for n,v in re.findall(r'#define (USB_DEVICE_ID_RAZER_\w+)\s+(0x[0-9A-Fa-f]+)',h)}
def clean(s): s=re.sub(r'/\*.*?\*/','',s,flags=re.S); return re.sub(r'//[^\n]*','',s)
def switches(body):   # bloques switch(device->usb_pid) de primer nivel
    for m in re.finditer(r'switch\s*\(\s*(?:device->usb_pid|usb_dev->descriptor\.idProduct)\s*\)\s*\{',body):
        d=1;i=m.end()
        while d: d+={'{':1,'}':-1}.get(body[i],0); i+=1
        yield body[m.end():i-1]
def arms(sw):   # [(casos, codigo)] con caida entre casos
    toks=re.split(r'(case\s+USB_\w+\s*:|default\s*:)',sw); cur=[];res=[]
    k=1
    while k<len(toks):
        cur.append(re.sub(r'case\s+|\s*:','',toks[k])); code=toks[k+1]
        if code.strip(): 
            # termina en break o return de primer nivel
            depth=0;top=''
            for ch in code:
                if ch=='{':depth+=1
                if depth==0:top+=ch
                if ch=='}':depth-=1
            end=bool(re.search(r'\b(break|return)\b',top)); res.append((list(cur),code,end)); 
            cur=[] if end else cur
        k+=2
    return res
for kind,f in (('r','razermouse_driver'),('t','razerkbd_driver')):
    P=pids(open(f'{R}/driver/{f}.h').read()); src=clean(open(f'{R}/driver/{f}.c').read()); T={}
    for n,b in funcs(src):
        for sw in switches(b):
            for cs,code,end in arms(sw):
                for c in cs:
                    if c in P: T.setdefault(P[c],{}).setdefault(n[11:],[]).append(re.sub(r'\s+',' ',code).strip())
    out[kind]={'%04x'%k:v for k,v in T.items()}; out[kind+'n']={'%04x'%v:k[20:] for k,v in P.items()}
import ast,glob
meth={}
for f in ('mouse','keyboards','headsets'):
    t=ast.parse(open(f'{R}/daemon/openrazer_daemon/hardware/{f}.py').read()); C={}
    for c in t.body:
        if isinstance(c,ast.ClassDef):
            a={}
            for b in c.bases: a.update(C.get(getattr(b,'id',''),{}))
            for s in c.body:
                if isinstance(s,ast.Assign):
                    try: a[s.targets[0].id]=ast.literal_eval(s.value)
                    except Exception:
                        try: a[s.targets[0].id]=eval(compile(ast.Expression(s.value),'','eval'),{'__builtins__':{}},{k:v.get('METHODS') if 0 else type('x',(),v) for k,v in C.items()}|a)
                        except Exception as e: a.setdefault('_bad',[]).append(s.targets[0].id)
            C[c.name]=a
            if 'USB_PID' in a: meth['%04x'%a['USB_PID']]={'f':f,'c':c.name,**{k:a.get(k) for k in('METHODS','DPI_MAX','POLL_RATES','MATRIX_DIMS','_bad')}}
out['m']=meth
print(len(out['r']),len(out['t']),len(meth))
o=out; M=o['m']; J=lambda v,f:' ## '.join(v.get(f,[])); tid=lambda s:[int(x,16) for x in re.findall(r'transaction_id\.id = (0x\w+)',s)]
src=re.sub(r'/\*.*?\*/|//[^\n]*','',open(R+'/driver/razerkbd_driver.c').read(),flags=re.S); idx={}
names={v:k for k,v in o['tn'].items()}
b=re.search(r'static void razer_get_report_params\(.*?\n\}',src,re.S)[0]; cur=[]
for l in b.split('\n'):
    m=re.search(r'case USB_DEVICE_ID_RAZER_(\w+):',l)
    if m: cur.append(m[1])
    m=re.search(r'\*report_index = (0x\w+)',l)
    if m:
        for c in cur:
            if c in names: idx[names[c]]=int(m[1],16)
    if 'break' in l: cur=[]
rows=[]; skip=[]
Z={'logo':4,'scroll':1,'left':0x11,'right':0x10,'backlight':5}
for k in 'rt':
    for p,v in o[k].items():
        nm=o[k+'n'][p]; m=M.get(p,{}); me=m.get('METHODS') or []
        if 'BLADE' in nm or 'BOOK' in nm: skip.append(nm); continue
        f={}
        if k=='r':
            rd=J(v,'read_dpi'); wd=J(v,'write_dpi')
            if 'get_dpi_xy(' in rd and m.get('DPI_MAX') and tid(rd)==tid(wd): f['dpi']='%02x:%d:%d'%(tid(rd)[0],1 if '(VARSTORE' in rd else 0,m['DPI_MAX'])
        rp,wp=J(v,'read_poll_rate'),J(v,'write_poll_rate')
        if 'polling_rate' in rp and 'orochi2011' not in wp and 'deathadder3' not in wp and tid(wp):
            two='rate2(' in wp; assert two==('rate2(' in rp),nm; t=tid(wp); rates=m.get('POLL_RATES') or [125,500,1000]
            f['hz']='%d:%02x:%02x:%s:%s'%(2 if two else 1,tid(rp)[0],t[0],'%02x'%t[1] if len(t)>1 else '-',','.join(map(str,rates)))
        c=J(v,'read_charge_level')
        if c and ('get_battery' in me): f['bat']='%02x'%tid(c)[0]
        br=J(v,'read_matrix_brightness'); lb=J(v,'read_led_brightness'); zones=[z for n,z in Z.items() if f'set_{n}_brightness' in me]
        def form(s): return 'e' if 'extended_matrix_get' in s else 's' if 'standard_get_led' in s else ''
        def led(s): return 0 if 'ZERO_LED' in s else 4 if 'LOGO_LED' in s else 5
        if 'dock' in br: br=''
        if br and form(br) and (k=='t' or 'set_brightness' in me): f['bri']='%s:%02x:%d:%02x'%(form(br),tid(br)[0],2 if 'active_varstore' in br else 1,led(br))
        elif lb and zones: f['bri']='%s:%02x:1:%s'%(form(lb),tid(lb)[0],','.join('%02x'%z for z in zones))
        # efectos: apagado, fijo, espectro
        if k=='t': st,no,sp,fz=[J(v,'write_matrix_effect_'+x) for x in('static','none','spectrum')]+[['05']]
        else:
            fz=['%02x'%z for n,z in Z.items() if any(x.startswith(f'set_{n}_static') for x in me)]
            if J(v,'write_matrix_effect_static') and 'set_static_effect' in me: st,no,sp=[J(v,'write_matrix_effect_'+x) for x in('static','none','spectrum')]; fz=['00']
            else: st,no,sp=[J(v,'write_matrix_effect_%s_common'%x) for x in('static','none','spectrum')]
        def fx(s,w): return 'm' if 'mouse_extended_matrix_effect_'+w in s else 'e' if 'extended_matrix_effect_'+w in s else 'x' if 'standard_matrix_effect_'+w in s else 'c' if 'set_led_rgb' in s or ('set_led_state' in s) else ''
        a,b_,c_=fx(st,'static'),fx(no,'none'),fx(sp,'spectrum'); rgb='struct razer_rgb' in st
        if a and a==c_ and b_ in(a,'') and rgb and fz and 'naga' not in st and len(set(tid(st)+tid(no)+tid(sp)))==1 and any('static' in x for x in me):
            f['luz']='%s:%02x:%d:%s'%(a if b_ else a.upper(),tid(st)[0],2 if 'active_varstore' in st else 1,','.join(fz))
        if not f: skip.append(nm); continue
        i={'NAGA_X':3,'BASILISK_V3':3,'BASILISK_V3_35K':3,'VIPER_V4_PRO_WIRED':3,'VIPER_V4_PRO_WIRELESS':3}.get(nm,0) if k=='r' else idx.get(p)
        if i is None: i=1
        rows.append((p,k,i,f,nm))
rows.sort(); L=['# Aparatos Razer: qué órdenes admite cada modelo exacto. Generado a partir de OpenRazer (GPL-2.0-or-later) con docs/razer.py','# número|tipo|interfaz|función=identificador:datos …']
for p,k,i,f,nm in rows: L.append('%s|%s|%d|%s'%(p,k,i,' '.join(a+'='+b for a,b in f.items())))
open(sys.argv[2],'w',encoding='utf-8',newline='\n').write('\n'.join(L)+'\n'); print(len(rows),'modelos; fuera:',skip)
