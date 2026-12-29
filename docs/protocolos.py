"""Comprueba docs/PROTOCOLOS.md: cada número USB contra el proyecto que se cita y contra lo que trae Dubhub.

Uso: python docs/protocolos.py CARPETA   (con HeadsetControl, OpenRGB, openrazer, mouse-protocol, keyboard-protocol, libratbag, Solaar y ckb-next dentro)
Solo lee texto; no ejecuta nada de esos proyectos."""
import re, sys
from pathlib import Path

sys.stdout.reconfigure(encoding="utf-8")
RAIZ = Path(__file__).resolve().parent.parent
LISTAS = {"OpenMouse teclados": "keyboard-protocol/src", "HeadsetControl": "HeadsetControl/lib/devices", "OpenRGB": "OpenRGB/Controllers", "OpenRazer": "openrazer/daemon/openrazer_daemon/hardware",
          "OpenMouse": "mouse-protocol/src", "libratbag": "libratbag/data/devices", "Solaar": "Solaar/lib/logitech_receiver", "ckb-next": "ckb-next/src/daemon"}


def textos(carpeta):
    return [p.read_text("utf-8", "ignore").lower() for p in carpeta.rglob("*") if p.suffix in (".hpp", ".h", ".cpp", ".py", ".ts", ".device", ".c") and ".test." not in p.name]


def marcas(carpeta, visto={}):   # el número de la marca suele estar en otro archivo del proyecto
    return visto.setdefault(carpeta, textos(carpeta) + textos(carpeta.parent))


def main():
    base, fallos, vistos, cache = Path(sys.argv[1]), [], 0, {}
    propios = set(re.findall(r'L"1532:([0-9a-f]{4})"', (RAIZ / "src/auriculares.cpp").read_text("utf-8")))
    razer = propios | {l.split("|")[0] for l in (RAIZ / "src/razer.txt").read_text("utf-8").splitlines() if l[:1] != "#"}
    for linea in (RAIZ / "docs/PROTOCOLOS.md").read_text("utf-8").splitlines():
        ids = re.findall(r"\b([0-9a-f]{4}):([0-9a-f]{4})\b", linea)
        if not linea.startswith("|") or not ids:
            continue
        celdas = [c.strip() for c in linea.strip("|").split("|")]
        fuente = None if celdas[-1].startswith("[") else next((f for f in LISTAS if f in celdas[-1]), None)
        for vid, pid in ids:
            vistos += 1
            nombre = f"{celdas[0]} {vid}:{pid}"
            if fuente:
                t = cache.setdefault(fuente, textos(base / LISTAS[fuente]))
                if not t:
                    fallos.append(f"{nombre}: falta la carpeta de {fuente}")
                elif not any(re.search(rf"(0x|:){pid}\b", x) for x in t):
                    fallos.append(f"{nombre}: no está en {fuente}")
                elif fuente != "OpenRazer" and vid != "046d" and not any(re.search(rf"(0x|:){vid}\b", x) for x in marcas(base / LISTAS[fuente])):
                    fallos.append(f"{nombre}: {fuente} no usa la marca {vid}")
            elif "github.com" not in celdas[-1]:
                fallos.append(f"{nombre}: sin fuente")
            perfil, hoy = (RAIZ / f"dispositivos/{vid}-{pid}.txt").exists(), " ".join(celdas[2:])
            if vid == "1532" and ("Básico" in hoy) == (pid in razer):
                fallos.append(f"{nombre}: lo que dice de hoy no coincide con src/razer.txt")
            if vid in ("03f0", "0951", "1038", "1b1c") and ("Completo" in hoy) != perfil:
                fallos.append(f"{nombre}: lo que dice de hoy no coincide con dispositivos/")
    print("\n".join(fallos) or "Todo coincide", f"\n{vistos} números revisados, {len(fallos)} fallos")
    return bool(fallos)


if __name__ == "__main__":
    sys.exit(main())
