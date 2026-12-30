# Servidor de reportes

Guarda en SQLite los reportes que las personas envían desde Dubhub. Un solo archivo, sin dependencias.

- **Probar:** `python servidor/probar.py`
- **Instalar:** construye el `Dockerfile`, define `CLAVE` (32 letras o más) y monta un volumen en `/datos`. Ponlo detrás de un proxy con HTTPS que agregue `X-Forwarded-For`.
- **Conectar la app:** pon la dirección, terminada en `/`, en `SERVIDOR` de `src/reporte.cpp`. Vacía, los reportes van a GitHub.
- **Leer lo nuevo:** `curl -H "Authorization: Bearer $CLAVE" "$SERVIDOR/reportes?estado=nuevo"`
- **Ver qué equipos tiene la gente:** `/equipos`, y `/equipos?falta=1` para los que Dubhub aún no conoce ni ajusta. Salen del informe que acompaña a cada reporte.
- **Marcar como resuelto:** `PATCH /reportes/12` con `{"estado": "resuelto", "arreglado": "1.0.0 beta 5"}`

Límites: 5 reportes por hora y 20 al día por conexión, 500 al día en total. Cada envío tiene 10 segundos y cada conexión puede tener 4 abiertos a la vez. No guarda direcciones IP. Los reportes cerrados se borran a los 180 días y todos al año. Si cambias algo de esto, cambia también [PRIVACIDAD.md](../PRIVACIDAD.md).
