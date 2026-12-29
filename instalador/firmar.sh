#!/bin/sh
# Escribe version.txt firmado para Dubhub-Instalar.exe. Uso: sh instalador/firmar.sh 1.14.0.0 v1.14.0 "1.14.0 beta"
# La clave privada vive fuera del repositorio. Sin ella nadie puede enviar una actualización a quienes usan Dubhub
set -e
clave="${CLAVE:-$HOME/.dubhub/firma.pem}"; exe="${EXE:-Dubhub-Instalar.exe}"; sale="${SALE:-version.txt}"
[ $# -eq 3 ] || { echo "Faltan datos: versión, etiqueta y nombre"; exit 1; }
sha=$(openssl dgst -sha256 -r "$exe" | cut -c1-64)
printf 'version=%s\netiqueta=%s\nnombre=%s\nsha256=%s\n' "$1" "$2" "$3" "$sha" > "$sale"
f=$(openssl dgst -sha256 -sign "$clave" "$sale" | od -An -v -tx1 | tr -d ' \n')
printf 'firma=%s\n' "$f" >> "$sale"
echo "Listo: $sale"
