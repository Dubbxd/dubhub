# SPDX-License-Identifier: GPL-3.0-only
"""Prueba reportes.py con una base temporal: python servidor/probar.py"""
import json, os, socket, sqlite3, subprocess, sys, tempfile, time, threading, urllib.error, urllib.request
s = socket.socket(); s.bind(("127.0.0.1", 0)); P = s.getsockname()[1]; s.close(); K = "p" * 40; malos = 0
T = tempfile.TemporaryDirectory(ignore_cleanup_errors=True); E = dict(os.environ, CLAVE=K, BASE=os.path.join(T.name, "r.db"), PUERTO=str(P), PLAZO="4"); A = [sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "reportes.py")]
def pide(m, ruta, d=None, clave=None, ip="1.1.1.1", crudo=None, tipo="application/json"):
    h = {"X-Forwarded-For": ip}; b = crudo if crudo is not None else json.dumps(d).encode() if d is not None else None
    if b is not None: h["Content-Type"] = tipo
    if clave: h["Authorization"] = "Bearer " + clave
    try:
        with urllib.request.urlopen(urllib.request.Request(f"http://127.0.0.1:{P}{ruta}", b, h, method=m), timeout=20) as r: return r.status, json.loads(r.read())
    except urllib.error.HTTPError as e: return e.code, json.loads(e.read())
def t(n, ok, x=""):
    global malos; malos += not ok; print("bien " if ok else "FALLO", n, "" if ok else x)
def abre():
    p = subprocess.Popen(A, env=E)
    for _ in range(50):
        try: pide("GET", "/salud"); return p
        except OSError: time.sleep(.1)
    raise SystemExit("no arranca")
t("sin clave no arranca", subprocess.run(A, env=dict(E, CLAVE="corta"), capture_output=True).returncode != 0); p = abre()
try:
    B = {"tipo": "problema", "texto": "No suena\nel micrófono ñ 😀", "version": "Dubhub 1", "informe": "a|b"}; r = pide("POST", "/reportes", B); t("guarda", r == (201, {"numero": 1}), r)
    t("leer sin clave", pide("GET", "/reportes")[0] == 401); t("leer con otra clave", pide("GET", "/reportes", clave="x" * 40)[0] == 401); r = pide("GET", "/reportes", clave=K)[1]["reportes"]; t("se lee igual", r[0]["texto"] == B["texto"] and r[0]["estado"] == "nuevo", r); t("no guarda la IP", "1.1.1.1" not in json.dumps(r))
    for n, d in (("tipo raro", dict(B, tipo="x")), ("vacío", dict(B, texto=" ")), ("muy largo", dict(B, texto="a" * 4001)), ("texto que es número", dict(B, texto=5)), ("lista", [1])): t(n, pide("POST", "/reportes", d, ip="2.2.2.2")[0] == 400)
    t("no es JSON", pide("POST", "/reportes", crudo=b"{mal", ip="2.2.2.2")[0] == 400); t("JSON muy anidado", pide("POST", "/reportes", crudo=b"[" * 60000, ip="2.2.2.2")[0] == 400); t("otro formato", pide("POST", "/reportes", crudo=b"a=1", tipo="text/plain", ip="2.2.2.2")[0] == 400)
    try: c = pide("POST", "/reportes", crudo=b"a" * 70000, ip="2.2.2.2")[0]
    except OSError: c = 400   # corta antes de leerlo todo
    t("enorme", c == 400, c)
    r = pide("POST", "/reportes", dict(B, texto="'); DROP TABLE reportes;--"), ip="3.3.3.3"); t("inyección no hace nada", r[0] == 201 and len(pide("GET", "/reportes", clave=K)[1]["reportes"]) == 2)
    q = [pide("POST", "/reportes", B, ip="4.4.4.4")[0] for _ in range(6)]; t("frena a quien envía muchos", q == [201] * 5 + [429], q); t("cambiar la cabecera no lo salta", pide("POST", "/reportes", B, ip="9.9.9.9, 4.4.4.4")[0] == 429); t("los demás siguen", pide("POST", "/reportes", B, ip="5.5.5.5")[0] == 201)
    def lento(ip, largo=60000):   # empieza a enviar y no termina
        c = socket.create_connection(("127.0.0.1", P), 10); c.sendall(f"POST /reportes HTTP/1.1\r\nHost: a\r\nX-Forwarded-For: {ip}\r\nContent-Type: application/json\r\nContent-Length: {largo}\r\n\r\n{{".encode()); return c
    def dice(c):
        try: return c.recv(99).split(b" ")[1:2]
        except OSError: return None
    L = [lento("10.0.0.1") for _ in range(40)]; time.sleep(.5); h = time.time(); r = pide("GET", "/salud")[0], pide("GET", "/reportes", clave=K)[0], pide("PATCH", "/reportes/1", {"nota": ""}, K, "10.0.0.2")[0]; h = time.time() - h; t("40 envíos lentos no lo frenan", r == (200,) * 3 and h < 1, (r, h)); t("de cada quien, 4 a la vez", pide("POST", "/reportes", B, ip="10.0.0.1")[0] == 429); [c.close() for c in L]
    L = [lento(f"10.1.0.{i}") for i in range(70)]; time.sleep(.5); h = time.time(); r = pide("GET", "/salud")[0], pide("GET", "/reportes", clave=K)[0]; h = time.time() - h; t("ni desde 70 sitios", r == (200, 200) and h < 1, (r, h)); [c.close() for c in L]; time.sleep(.5)
    c = lento("10.2.0.1"); h = time.time()
    try:
        while time.time() - h < 12: c.sendall(b"a"); time.sleep(.3)
    except OSError: pass
    h = time.time() - h; c.close(); t("a cuentagotas, se corta a tiempo", h < 7, h); t("y luego deja enviar", pide("POST", "/reportes", dict(B, tipo="x"), ip="10.2.0.1")[0] == 400)
    q = [pide("POST", "/reportes", B, ip=f"2001:db8:1:1::{i}")[0] for i in range(6)]; r = pide("POST", "/reportes", B, ip="2001:db8:1:2::1"); t("una casa IPv6 cuenta como una", q == [201] * 5 + [429] and r[0] == 201, q); [pide("DELETE", f"/reportes/{r[1]['numero'] - k}", clave=K) for k in range(6)]
    t("cambiar sin clave", pide("PATCH", "/reportes/1", {"estado": "resuelto"})[0] == 401); t("estado raro", pide("PATCH", "/reportes/1", {"estado": "x"}, K)[0] == 400); t("lo resuelve", pide("PATCH", "/reportes/1", {"estado": "resuelto", "arreglado": "beta 5"}, K)[0] == 200); r = pide("GET", "/reportes?estado=resuelto", clave=K)[1]["reportes"]; t("filtra", len(r) == 1 and r[0]["arreglado"] == "beta 5")
    t("borrar sin clave", pide("DELETE", "/reportes/2")[0] == 401); t("borra", pide("DELETE", "/reportes/2", clave=K)[0] == 200); t("ruta que no existe", pide("GET", "/../etc/passwd")[0] == 404); n0 = len(pide("GET", "/reportes", clave=K)[1]["reportes"])
    R = []; h = [threading.Thread(target=lambda i=i: R.append(pide("POST", "/reportes", B, ip=f"7.7.7.{i}")[0])) for i in range(40)]; [x.start() for x in h]; [x.join() for x in h]; t("40 a la vez", R == [201] * 40 and len(pide("GET", "/reportes", clave=K)[1]["reportes"]) == n0 + 40, R)
    I = "INFORME\n\n== Conectado por USB o Bluetooth ==\n9886:0050  ASTRO A30\n   canal ff00:0001  envía 64  recibe 64  feature 0\n3151:4011  (sin nombre)  Bluetooth  [en el catálogo]\n1234:abcd  Raro\n\n== Lo que Dubhub ya puede ajustar ==\nAudífonos: A30  9886:0050\n   Volumen 0-100, Silenciado\nRatón: Raro  1234:abcd\n   nada todavía\nPantalla: C32F391\n   Brillo 0-100\n   DDC/CI: (prot(monitor))\n"
    n = pide("POST", "/reportes", dict(B, informe=I), ip="6.6.6.6")[1]["numero"]; pide("POST", "/reportes", dict(B, informe=I), ip="6.6.6.6"); t("equipos sin clave", pide("GET", "/equipos")[0] == 401); r = {x["id"]: x for x in pide("GET", "/equipos", clave=K)[1]["equipos"]}
    t("saca los equipos", len(r) == 4 and r["Pantalla: C32F391"]["ajustes"] == "Brillo 0-100" and r["9886:0050"]["veces"] == 2 and r["9886:0050"]["nombre"] == "ASTRO A30" and "ff00:0001" in r["9886:0050"]["canales"] and "Volumen" in r["9886:0050"]["ajustes"], r); t("sin nombre y Bluetooth", r["3151:4011"]["nombre"] == "" and r["3151:4011"]["bluetooth"] and r["3151:4011"]["catalogo"], r)
    r = pide("GET", "/equipos?falta=1", clave=K)[1]["equipos"]; t("los que faltan", [x["id"] for x in r] == ["1234:abcd"], r); pide("DELETE", f"/reportes/{n}", clave=K); r = pide("GET", "/equipos", clave=K)[1]["equipos"]; t("se borran con su reporte", r[0]["veces"] == 1, r); pide("DELETE", f"/reportes/{n + 1}", clave=K)
    S = "0123456789ABCDEF0123456789ABCDEF"; J = f"== Conectado por USB o Bluetooth ==\n1e71:2136  {S}\n   canal 0001:0006  envía 2  recibe 9  feature 0\n0951:171f  HyperX QuadCast S\n\n== Lo que Dubhub ya puede ajustar ==\nTeclado: {S}  1e71:2136\n   Brillo 0-4\nSonido: Buds 00:1A:7D:DA:71:13\n   Volumen 0-100\nPantalla: G27FC\n   Brillo 0-100\n   DDC/CI: (cmds(010203070C4EF3E3)vcp(020405080B0C101214))\n\n== Modelos ==\nTarjeta gráfica: MSI RTX 3070 Ti  10DE:2482, fabricante 1462:5052"
    m = pide("POST", "/reportes", dict(B, informe=J), ip="8.8.1.1")[1]["numero"]; g = lambda: (next(x["informe"] for x in pide("GET", "/reportes", clave=K)[1]["reportes"] if x["numero"] == m), json.dumps(pide("GET", "/equipos", clave=K)[1], ensure_ascii=False)); i, q = g()
    t("quita números de serie", S not in i + q and "DA:71:13" not in i + q and "1e71:2136  [código]" in i and "HyperX QuadCast S" in i and "010203070C4EF3E3" in i and "10DE:2482, fabricante 1462:5052" in i, i)
    p.terminate(); p.wait(); c = sqlite3.connect(E["BASE"]); c.execute("UPDATE reportes SET informe = ? WHERE numero = ?", (J, m)); c.execute("UPDATE equipos SET nombre = ? WHERE reporte = ? AND id = '1e71:2136'", (S, m)); c.commit(); c.close(); p = abre(); i, q = g(); t("limpia los que ya estaban", S not in i + q and "1e71:2136  [código]" in i and '"1e71:2136"' in q, i); pide("DELETE", f"/reportes/{m}", clave=K)
    p.terminate(); p.wait(); c = sqlite3.connect(E["BASE"])
    for e, d in (("resuelto", 181), ("nuevo", 366), ("nuevo", 181), ("resuelto", 10)): c.execute("INSERT INTO reportes(tipo, texto, version, estado, fecha, cambio) VALUES('idea', 'viejo', '', ?, datetime('now', ?), datetime('now', ?))", (e, f"-{d} days", f"-{d} days"))
    c.commit(); c.close(); p = abre(); time.sleep(1); r = [x for x in pide("GET", "/reportes", clave=K)[1]["reportes"] if x["texto"] == "viejo"]; t("borra solo lo vencido", sorted(x["estado"] for x in r) == ["nuevo", "resuelto"], r)
    for x in r: pide("DELETE", f"/reportes/{x['numero']}", clave=K)
    t("al reiniciar sigue todo", len(pide("GET", "/reportes", clave=K)[1]["reportes"]) == n0 + 40)
finally: p.terminate(); p.wait()
print(malos, "fallos"); sys.exit(malos > 0)
