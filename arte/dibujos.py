"""Crea las imagenes de los aparatos que van dentro de Dubhub, a partir de modelos 3D propios.
Uso: python arte/dibujos.py [aparato ...] [--rapido]     Necesita Pillow, numpy y Edge o Chrome (variable NAVEGADOR).
El calculo se hace aqui una sola vez; el programa solo muestra los PNG."""
import http.server, os, subprocess, sys, tempfile, threading
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

AQUI = os.path.dirname(os.path.abspath(__file__))
RES = os.path.join(AQUI, "..", "src", "res")
NAV = os.environ.get("NAVEGADOR", r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe")
R = (254, 452); RR = (300, 452)
MEDIDAS = {"yeti0": (205, 451), "yeti1": (208, 450), "yeti2": (205, 451), "micro": (205, 451), "rog": (338, 452), "raton": R, "monitor": (482, 452), "cam": (576, 452), "teclado": (692, 240), "gpu": (692, 359), "cascos": (420, 452),
           "r_blanco": R, "r_diestro": R, "r_cable": R, "r_panal": R, "r_oficina": R, "r_botones": RR, "r_ergo": RR, "r_vertical": RR, "m_arana": (230, 452), "m_placa": (250, 452), "m_orbe": (300, 452), "m_radio": (330, 452), "m_estudio": (230, 452), "m_mano": (190, 452), "m_retro": (270, 452), "m_brazo": (250, 452), "c_barra": (500, 452), "c_redonda": (340, 452), "c_capsula": (420, 452), "c_cuadro": (300, 452), "c_ptz": (330, 452), "p_v": (482, 452), "p_alas": (660, 452), "a_lado": (330, 452), "a_frente": (420, 452), "o_altavoz": (420, 452), "t_tkl": (546, 236), "t_75": (500, 236), "t_60": (466, 206), "t_oficina": (692, 226), "t_blanco": (546, 236), "t_reposo": (692, 330),
           "a_boton": (338, 452), "m_caja": (520, 330), "p_ancha": (692, 400),
           "b_placa": (420, 452), "l_laptop": (600, 452), "teclado_grande": (2176, 734)}
SOMBRA = {"l_laptop": 236, "b_placa": 170, "yeti0": 74, "yeti1": 74, "yeti2": 74, "micro": 64, "rog": 130, "raton": 78, "monitor": 104, "cam": 56, "teclado": 300, "gpu": 280, "cascos": 120,
          "r_blanco": 78, "r_diestro": 78, "r_cable": 78, "r_panal": 78, "r_oficina": 74, "r_botones": 84, "r_ergo": 90, "r_vertical": 90, "m_arana": 72, "m_placa": 76, "m_orbe": 96, "m_radio": 68, "m_estudio": 70, "m_mano": 20, "m_retro": 90, "m_brazo": 68, "c_barra": 64, "c_redonda": 44, "c_capsula": 54, "c_cuadro": 48, "c_ptz": 112, "p_v": 120, "p_alas": 120, "a_lado": 80, "a_frente": 130, "o_altavoz": 160, "t_tkl": 230, "t_75": 210, "t_60": 190, "t_oficina": 300, "t_blanco": 230, "t_reposo": 300, "a_boton": 130, "m_caja": 210, "p_ancha": 190}
llega = {}


class Servidor(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass

    def do_GET(self):
        r = self.path.split("?")[0]
        f = {"/": "estudio.html", "/modelos.js": "modelos.js", "/f600.ttf": os.path.join(RES, "f600.ttf")}.get(r)
        self.send_response(200 if f else 404)
        self.send_header("Content-Type", "text/javascript" if r.endswith("js") else "font/ttf" if r.endswith("ttf") else "text/html; charset=utf-8")
        self.end_headers()
        if f: self.wfile.write(open(os.path.join(AQUI, f), "rb").read())

    def do_POST(self):
        d = self.rfile.read(int(self.headers["Content-Length"]))
        llega["d"] = d.decode("utf-8", "replace") if self.path == "/error" else d
        self.send_response(200); self.end_headers(); llega["ya"].set()


def revela(d, w, h, z):   # de luz a color: exposicion, curva de pelicula y transparencia
    a = np.frombuffer(d, "<f4").reshape(h * z, w * z, 4)
    a = a.reshape(h, z, w, z, 4).mean((1, 3))
    al = a[..., 3:4].clip(0, 1); c = (a[..., :3] / np.maximum(al, 1e-3)) * .56
    c = (c * (2.51 * c + .03)) / (c * (2.43 * c + .59) + .14)
    c = np.where(c <= .0031308, 12.92 * c, 1.055 * c.clip(1e-6) ** (1 / 2.4) - .055)
    return Image.fromarray((np.dstack([c.clip(0, 1), al]) * 255 + .5).astype("uint8"), "RGBA")


def crea(n, puerto, muestras, z=2, destino=None):
    w, h = MEDIDAS[n]; llega.clear(); llega["ya"] = threading.Event()
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as t:
        p = subprocess.Popen([NAV, "--headless=new", "--use-angle=" + os.environ.get("ANGLE", "d3d11"), "--ignore-gpu-blocklist", "--no-first-run", f"--user-data-dir={t}", f"http://127.0.0.1:{puerto}/?m={n}&n={muestras}&z={z}"], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        ok = llega["ya"].wait(90); subprocess.run(["taskkill", "/F", "/T", "/PID", str(p.pid)], capture_output=True)
    d = llega.get("d")
    if not ok or isinstance(d, str): print(n, "FALLO", (d or "sin respuesta")[:900]); return
    i = revela(d, w, h, z)
    if n in SOMBRA:
        s = Image.new("L", (w * 2, h * 2)); r = SOMBRA[n]; y = h - 28
        ImageDraw.Draw(s).ellipse([(w / 2 - r) * 2, (y - 5) * 2, (w / 2 + r) * 2, (y + 7) * 2], fill=120)
        s = s.filter(ImageFilter.GaussianBlur(11)).resize((w, h)); f = Image.new("RGBA", (w, h)); f.putalpha(s); f.alpha_composite(i); i = f
    i.save(destino or os.path.join(RES, n + ".png"), optimize=True); print(n, "listo")


def abre():
    s = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Servidor); threading.Thread(target=s.serve_forever, daemon=True).start(); return s.server_address[1]


if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if not x.startswith("--")]; puerto = abre()
    for n in a or list(SOMBRA): crea(n, puerto, 40 if "--rapido" in sys.argv else 500)
