# SPDX-License-Identifier: GPL-3.0-only
"""Recibe los reportes que las personas envían desde Dubhub y los guarda en SQLite. Solo usa la biblioteca de Python.

POST  /reportes      cualquiera: {"tipo", "texto", "version", "informe"}  ->  {"numero": 12}
GET   /reportes      con la clave: lista. Filtros: ?estado=nuevo&desde=10
PATCH /reportes/12   con la clave: {"estado", "nota", "arreglado"}
DELETE /reportes/12  con la clave
GET   /equipos       con la clave: dispositivos de todos los informes, del más visto al menos. ?falta=1: los que Dubhub aún no conoce ni ajusta
GET   /salud

No guarda direcciones IP ni datos de contacto. Los reportes cerrados se borran a los 180 días y todos al año (PRIVACIDAD.md).
"""
import hmac, ipaddress, json, os, re, sqlite3, sys, threading, time
from contextlib import contextmanager
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlsplit

TOKEN = os.environ.get("CLAVE", "")
DB = os.environ.get("BASE", "/datos/reportes.db")
POR_HORA, POR_PERSONA, POR_DIA, MAXIMO = 5, 20, int(os.environ.get("POR_DIA", "500")), 64 * 1024   # reportes por hora y por día de cada quien, y por día entre todos
PLAZO, A_LA_VEZ, LECTURAS = float(os.environ.get("PLAZO", "10")), 4, 64   # segundos para terminar de enviar, y envíos abiertos de cada quien y entre todos
TIPOS, ESTADOS = ("problema", "equipo", "idea"), ("nuevo", "en curso", "resuelto", "descartado")
candado, cupos, visitas, leyendo = threading.Lock(), threading.BoundedSemaphore(32), {}, {}
class Ocupado(Exception): pass
class Demasiados(Exception): pass

@contextmanager
def base():   # el cupo se ocupa solo mientras se usa la base: quien envía despacio no deja fuera a los demás
    if not cupos.acquire(timeout=5): raise Ocupado
    try:
        c = sqlite3.connect(DB, timeout=10)
        try:
            c.row_factory = sqlite3.Row; c.execute("PRAGMA foreign_keys=ON")
            with c: yield c
        finally: c.close()
    finally: cupos.release()

@contextmanager
def turno(quien):   # para recibir un envío
    with candado:
        if leyendo.get(quien, 0) >= A_LA_VEZ: raise Demasiados
        if sum(leyendo.values()) >= LECTURAS: raise Ocupado
        leyendo[quien] = leyendo.get(quien, 0) + 1
    try: yield
    finally:
        with candado:
            leyendo[quien] -= 1
            if not leyendo[quien]: del leyendo[quien]

def preparar():
    with base() as c:
        c.execute("PRAGMA journal_mode=WAL")
        c.execute("""CREATE TABLE IF NOT EXISTS reportes(numero INTEGER PRIMARY KEY AUTOINCREMENT, fecha TEXT NOT NULL DEFAULT (datetime('now')),
            tipo TEXT NOT NULL, texto TEXT NOT NULL, version TEXT NOT NULL, informe TEXT NOT NULL DEFAULT '',
            estado TEXT NOT NULL DEFAULT 'nuevo', nota TEXT NOT NULL DEFAULT '', arreglado TEXT NOT NULL DEFAULT '', cambio TEXT NOT NULL DEFAULT (datetime('now')))""")
        c.execute("CREATE INDEX IF NOT EXISTS por_estado ON reportes(estado, numero)")

        c.execute("""CREATE TABLE IF NOT EXISTS equipos(reporte INTEGER NOT NULL REFERENCES reportes(numero) ON DELETE CASCADE, id TEXT NOT NULL, nombre TEXT NOT NULL,
            bluetooth INTEGER NOT NULL, catalogo INTEGER NOT NULL, perfil INTEGER NOT NULL, canales TEXT NOT NULL, ajustes TEXT NOT NULL, PRIMARY KEY(reporte, id))""")
        for n, i in c.execute("SELECT numero, informe FROM reportes").fetchall():   # limpia lo que llegó antes de que existiera sinserie()
            if (s := sinserie(i)) != i: c.execute("UPDATE reportes SET informe = ? WHERE numero = ?", (s, n)); c.execute("DELETE FROM equipos WHERE reporte = ?", (n,)); guarda(c, n, s)

SERIE = re.compile(r"(?<![0-9A-Za-z])(?:(?=(?:[A-Za-z]*\d){4})[0-9A-Za-z]{12,}|(?:[0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2})(?![0-9A-Za-z])")
def sinserie(informe):   # las versiones anteriores a la beta 8 podían incluir el número de serie de un aparato que lo da como nombre
    return "\n".join(l if l.startswith("   DDC/CI") else SERIE.sub("[código]", l) for l in informe.split("\n"))
def guarda(c, n, informe):
    for k, q in equipos(informe).items(): c.execute("INSERT INTO equipos VALUES(?,?,?,?,?,?,?,?)", (n, k, q["nombre"], q["bluetooth"], q["catalogo"], q["perfil"], "\n".join(q["canales"]), "\n".join(q["ajustes"])))
def equipos(informe):   # lee el texto que crea report() en src/perfiles.cpp
    r, ultimo, parte = {}, None, 0
    for l in informe.split("\n"):
        if l.startswith("== "): parte += 1; ultimo = None; continue
        if parte == 1:
            m = re.match(r"([0-9a-f]{4}:[0-9a-f]{4})  (.*)", l)
            if m:
                n = re.split(r"  (?=Bluetooth|\[)", m[2])[0].strip()
                ultimo = r.setdefault(m[1], {"nombre": "" if n == "(sin nombre)" else n[:120], "bluetooth": "  Bluetooth" in l, "catalogo": "[en el catálogo]" in l, "perfil": "[con perfil]" in l, "canales": [], "ajustes": []})
            elif ultimo and l.startswith("   canal "): ultimo["canales"].append(" ".join(l.split()[1:])[:120])
        elif parte == 2:
            m = re.match(r"(\S[^:]*: )(.*?)(?:  ([0-9a-f]{4}:[0-9a-f]{4}))?$", l)
            if m:   # cámaras, pantallas y sonido no traen canales: se guardan por su nombre
                k = m[3] or (m[1] + m[2])[:140]; ultimo = r.setdefault(k, {"nombre": m[2][:120], "bluetooth": False, "catalogo": False, "perfil": False, "canales": [], "ajustes": []}); ultimo["nombre"] = ultimo["nombre"] or m[2][:120]
            elif not l.startswith(" "): ultimo = None
            elif ultimo and l.strip() != "nada todavía" and not l.startswith("   DDC/CI"): ultimo["ajustes"].append(l.strip()[:1000])
    return dict(list(r.items())[:60])

def purga():   # lo que promete PRIVACIDAD.md, aunque nadie envíe nada
    with base() as c: c.execute("DELETE FROM reportes WHERE fecha < datetime('now','-365 days') OR (estado IN ('resuelto','descartado') AND cambio < datetime('now','-180 days'))")
    t = time.time()
    with candado:
        for k in [k for k, v in visitas.items() if v[-1] < t - 86400]: del visitas[k]

def limpiar():
    while True:
        try: purga()
        except sqlite3.Error as e: print("error", type(e).__name__, file=sys.stderr, flush=True)
        time.sleep(3600)

def limpio(v, largo):
    if not isinstance(v, str): raise ValueError("texto")
    v = re.sub(r"[^\S\n]", " ", v.replace("\r\n", "\n")); v = "".join(x for x in v if x == "\n" or x.isprintable()).strip()
    if len(v) > largo: raise ValueError("largo")
    return v

def permitido(quien):   # solo en memoria: al reiniciar se olvida
    t = time.time()
    with candado:
        for k in [k for k, v in visitas.items() if v[-1] < t - 86400]: del visitas[k]
        dia = sum(1 for v in visitas.values() for x in v if x > t - 86400); v = [x for x in visitas.get(quien, []) if x > t - 86400]
        if dia >= POR_DIA or len(v) >= POR_PERSONA or sum(x > t - 3600 for x in v) >= POR_HORA: return False
        visitas[quien] = v + [t]; return True

class Pide(BaseHTTPRequestHandler):
    timeout = 15; server_version = "Dubhub"; sys_version = ""
    def log_message(self, *a): pass
    def da(self, codigo, cosa):
        b = json.dumps(cosa, ensure_ascii=False).encode(); self.send_response(codigo); self.send_header("Content-Type", "application/json; charset=utf-8"); self.send_header("Content-Length", str(len(b)))
        self.send_header("Cache-Control", "no-store"); self.send_header("X-Content-Type-Options", "nosniff"); self.send_header("Strict-Transport-Security", "max-age=31536000"); self.send_header("Connection", "close"); self.close_connection = True; self.end_headers(); self.wfile.write(b)
    def cuerpo(self):
        n = self.headers.get("Content-Length", "")
        if not n.isdigit() or int(n) > MAXIMO: raise ValueError("tamaño")
        if self.headers.get_content_type() != "application/json": raise ValueError("formato")
        with turno(self.quien()): b = self.recibe(int(n))
        d = json.loads(b.decode("utf-8"))
        if not isinstance(d, dict): raise ValueError("formato")
        return d
    def recibe(self, n):   # el plazo es para todo el envío, no para cada trozo
        b, fin = bytearray(), time.monotonic() + PLAZO
        while len(b) < n:
            q = fin - time.monotonic()
            if q <= 0: raise TimeoutError
            self.connection.settimeout(q); x = self.rfile.read1(n - len(b))
            if not x: raise ConnectionError
            b += x
        self.connection.settimeout(self.timeout); return bytes(b)
    def dueño(self): return hmac.compare_digest(self.headers.get("Authorization", "").encode("utf-8", "replace"), ("Bearer " + TOKEN).encode())
    def quien(self):   # el último lo pone el proxy, no la persona. En IPv6 cada casa tiene un bloque /64 entero, que cuenta como uno
        q = self.headers.get("X-Forwarded-For", self.client_address[0]).split(",")[-1].strip()
        try: i = ipaddress.ip_address(q)
        except ValueError: return q[:64]
        if i.version == 4: return str(i)
        return str(i.ipv4_mapped or ipaddress.ip_network((int(i) >> 64 << 64, 64)))
    def numero(self):
        m = re.fullmatch(r"/reportes/(\d{1,9})", urlsplit(self.path).path); return int(m[1]) if m else None
    def atiende(self, f):
        try: f()
        except Ocupado: self.da(503, {"error": "ocupado"})
        except Demasiados: self.da(429, {"error": "demasiados envíos a la vez"})
        except (ValueError, RecursionError): self.da(400, {"error": "datos no válidos"})
        except (ConnectionError, TimeoutError): pass
        except Exception as e: print("error", type(e).__name__, file=sys.stderr, flush=True); self.da(500, {"error": "fallo"})
    def do_POST(self): self.atiende(self.nuevo)
    def do_GET(self): self.atiende(self.lista)
    def do_PATCH(self): self.atiende(self.cambia)
    def do_DELETE(self): self.atiende(self.borra)
    def nuevo(self):
        if urlsplit(self.path).path != "/reportes": return self.da(404, {"error": "no existe"})
        d = self.cuerpo(); tipo = d.get("tipo"); texto = limpio(d.get("texto", ""), 4000); version = limpio(d.get("version", ""), 80); informe = sinserie(limpio(d.get("informe", ""), 30000))
        if tipo not in TIPOS or len(texto) < 5: raise ValueError("faltan datos")
        if not permitido(self.quien()): return self.da(429, {"error": "demasiados reportes, prueba más tarde"})
        with base() as c:
            n = c.execute("INSERT INTO reportes(tipo, texto, version, informe) VALUES(?,?,?,?)", (tipo, texto, version, informe)).lastrowid
            guarda(c, n, informe)
        self.da(201, {"numero": n})
    def lista(self):
        u = urlsplit(self.path)
        if u.path == "/salud": return self.da(200, {"bien": True})
        if u.path not in ("/reportes", "/equipos"): return self.da(404, {"error": "no existe"})
        if not self.dueño(): return self.da(401, {"error": "falta la clave"})
        q = parse_qs(u.query)
        if u.path == "/equipos":   # con MAX(reporte), SQLite toma los demás datos del informe más reciente
            with base() as c: r = [dict(x) for x in c.execute("SELECT id, nombre, COUNT(*) AS veces, MAX(reporte) AS ultimo, bluetooth, catalogo, perfil, canales, ajustes FROM equipos GROUP BY id ORDER BY veces DESC, id")]
            return self.da(200, {"equipos": [x for x in r if "falta" not in q or not (x["catalogo"] or x["perfil"] or x["ajustes"])][:1000]})
        e = q.get("estado", [""])[0]; desde = int(q.get("desde", ["0"])[0])
        with base() as c: r = [dict(x) for x in c.execute("SELECT * FROM reportes WHERE numero > ? AND (? = '' OR estado = ?) ORDER BY numero LIMIT 200", (desde, e, e))]
        self.da(200, {"reportes": r})
    def cambia(self):
        if not self.dueño(): return self.da(401, {"error": "falta la clave"})
        n = self.numero(); d = self.cuerpo()
        if n is None: return self.da(404, {"error": "no existe"})
        if "estado" in d and d["estado"] not in ESTADOS: raise ValueError("estado")
        v = {k: limpio(d[k], 2000) for k in ("estado", "nota", "arreglado") if k in d}
        if not v: raise ValueError("nada")
        with base() as c: k = c.execute("UPDATE reportes SET " + ", ".join(x + " = ?" for x in v) + ", cambio = datetime('now') WHERE numero = ?", (*v.values(), n)).rowcount
        self.da(200 if k else 404, {"cambiados": k})
    def borra(self):
        if not self.dueño(): return self.da(401, {"error": "falta la clave"})
        n = self.numero()
        with base() as c: k = c.execute("DELETE FROM reportes WHERE numero = ?", (n or 0,)).rowcount
        self.da(200 if k else 404, {"borrados": k})

if __name__ == "__main__":
    if len(TOKEN) < 32: sys.exit("Falta CLAVE, de 32 letras o más")
    preparar(); threading.Thread(target=limpiar, daemon=True).start(); ThreadingHTTPServer(("", int(os.environ.get("PUERTO", "8080"))), Pide).serve_forever()
