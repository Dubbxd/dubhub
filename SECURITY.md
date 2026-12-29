# Security · Seguridad

Please **do not open a public issue** for a vulnerability. Use **Security → Report a vulnerability** in this repository. Tell us the version, what can happen and how to reproduce it.

**No abras un issue público** para una vulnerabilidad. Usa **Security → Report a vulnerability** en este repositorio. Cuéntanos la versión, qué puede pasar y cómo reproducirlo.

## Known limitation · Limitación conocida

The optional voice filter is unsigned and needs `DisableProtectedAudioDG`, which lowers a Windows audio protection for the whole PC. It is off by default and turning it off restores the previous value.

El filtro de voz opcional no está firmado y necesita `DisableProtectedAudioDG`, que rebaja una protección de audio de Windows en todo el PC. Viene apagado, y al quitarlo se restaura el valor anterior.
