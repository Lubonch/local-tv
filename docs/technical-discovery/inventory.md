---
node: inventory
kind: inventory
read_when: verificar el alcance documentado de la semilla y las exclusiones aplicadas
generatedAt: '2026-12-20T20:16:43.245Z'
pluginVersion: '0.43.0'
skillVersion: '2.3'
---

# Alcance documentado

| Alcance | Documento | Motivo |
| --- | --- | --- |
| `src/index.html`, `src/main.ts`, `src/styles.css`, `src/app/app.*` | `overview.md`, `setup.md` | Arranque Angular 20 zoneless, shell raíz y estilos globales OSD |
| `src/app/components/folder-selector/**`, `src/app/services/file-system.service.ts`, `src/app/services/storage.service.ts` | `units/seleccion-de-carpetas.md` | Sintonía local, File System Access API y escaneo recursivo |
| `src/app/components/video-player/**`, `src/app/components/channel-grid/**`, `src/app/components/video-info-overlay/**`, `src/app/components/video-progress-bar/**`, `src/app/components/volume-control/**`, `src/app/services/playlist.service.*` | `units/reproductor-y-osd.md` | Reproducción aleatoria, OSD auto-ocultable, banner `AHORA`, atajos y grilla de canales |
| `src/app/components/overlay/**`, `src/app/components/weather-icon/**`, `src/app/services/clock.service.ts`, `src/app/services/weather.service.*` | `units/clima-y-overlay.md`, `integrations.md` | Reloj en tiempo real, cadena de clima/ubicación y selector manual de ciudad |
| `src/app/components/subtitle-control/**`, `src/app/components/random-mode-indicator/**`, `src/app/services/youtube.service.ts`, `src/app/services/logger.service.ts` | `units/_map.md`, `decisions.md` | Utilidad de logging y artefactos históricos inactivos |
| `src/environments/**`, `angular.json`, `package.json`, `tsconfig*.json`, `public/**`, `.github/workflows/**` | `setup.md`, `integrations.md`, `decisions.md` | Configuración de build, pruebas, CI/CD y riesgo de `npm run deploy` |
| `aspec/specs/**` | `index.md` | Especificaciones canónicas de comportamiento |

## Exclusiones declaradas en `.ancletorc`

- `docs/*.html`, `docs/*.js`, `docs/*.css`, `docs/*.ico`, `docs/.nojekyll`: espejo del build estático de GitHub Pages (artefactos compilados, no código fuente).
- `screenshots/**`: imágenes binarias de documentación.
- `package-lock.json`: lockfile de npm.
- `aspec/changes/**`: propuestas y cambios transitorios del flujo aspec.
- `.angular/**`: caché efímera de build de Angular CLI.
