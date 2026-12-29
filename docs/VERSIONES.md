# Versiones

Cada versión tiene tres números, por ejemplo **1.14.2**:

| Número | Cambia cuando |
| --- | --- |
| **1** | Dubhub cambia tanto que hay que volver a configurarlo, o deja de funcionar algo que ya usabas |
| **14** | Hay funciones, pantallas o aparatos nuevos. El último número vuelve a 0 |
| **2** | Solo se arregla algo |

La palabra «beta» seguirá hasta que las funciones principales estén probadas en más equipos reales.

Las primeras 13 se llamaron «1.0.0 beta 1» a «1.0.0 beta 13». La siguiente es la **1.14.0**, para no perder la cuenta. Las versiones publicadas no se renombran: sus instaladores y firmas dependen de ese nombre.

**Para publicar:** cambia los números solo en [`src/version.h`](../src/version.h). La etiqueta es `v1.14.0`. En `version.txt` se escribe con un cuarto número, `1.14.0.0`, porque las betas anteriores lo necesitan para encontrarla.

## English

Each version has three numbers, such as **1.14.2**: the first changes when Dubhub changes so much that you need to set it up again, the second when there are new features, screens or devices, and the third when something is only fixed.

The first 13 were called "1.0.0 beta 1" to "1.0.0 beta 13". The next one is **1.14.0**. Published versions are not renamed. To release, change the numbers only in [`src/version.h`](../src/version.h).
