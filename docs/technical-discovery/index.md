---
node: index
kind: router
read_when: elegir qué documento del technical seed leer según la pregunta sobre el repositorio
generatedAt: '2026-12-20T20:16:43.245Z'
pluginVersion: '0.43.0'
skillVersion: '2.3'
---

# Mapa de lectura técnica — Local TV

Usá esta tabla para abrir el documento exacto que responde tu consulta sin recorrer el repositorio manualmente.

| Si necesitás saber… | Documento | Dossier opcional |
| --- | --- | --- |
| Qué es Local TV, cómo se estructura la SPA Angular 20 y sus recorridos principales | `overview.md` | `units/_map.md` |
| Qué comandos correr para desarrollar, compilar, testear o desplegar | `setup.md` | — |
| Reglas clave, riesgos activos (protección de `docs/` en `npm run deploy`, código inactivo, volumen) y acoplamientos | `decisions.md` | — |
| Qué APIs externas y APIs del navegador usa la app (clima, IP, geocodificación, File System, GitHub Pages) | `integrations.md` | `units/clima-y-overlay.md` |
| Qué unidades existen en `src/app/` y cuál es el punto de entrada de cada una | `units/_map.md` | Dossier correspondiente |
| Cómo funciona la selección de carpetas locales, el escaneo recursivo y la transición al reproductor | `units/seleccion-de-carpetas.md` | `overview.md` |
| Cómo funciona la playlist aleatoria, los controles OSD, el banner `AHORA`, los atajos y la grilla de canales | `units/reproductor-y-osd.md` | `decisions.md` |
| Cómo funciona el reloj en vivo, la carrera geolocalización/IP, los fallbacks de clima y el selector manual de ciudad | `units/clima-y-overlay.md` | `integrations.md` |
| Qué áreas cubre el seed y cuáles quedaron excluidas | `inventory.md` | — |
| Qué aspectos no pudieron verificarse a partir del paquete estático | `unknowns.md` | — |

## Especificaciones canónicas relacionadas

- Contratos de comportamiento verificables: `aspec/specs/<capability>/spec.md`.
- Contexto de producto y comandos declarados: `PRODUCT.md` y `AGENTS.md`.
