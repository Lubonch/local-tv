---
node: units/_map
kind: overview
read_when: localizar cada unidad funcional del repositorio, su propósito, punto de entrada y dossier asociado
generatedAt: '2026-12-20T20:16:43.245Z'
pluginVersion: '0.43.0'
skillVersion: '2.3'
---

# Mapa de unidades — Local TV

| Unidad | Estado | Propósito | Punto de entrada | Dossier |
| --- | --- | --- | --- | --- |
| Shell de aplicación | Activa | Alterna entre selector de carpetas y reproductor según `PlaylistService.playlistLoaded$` | `src/app/app.ts` | — (`overview.md`) |
| Selección de carpetas | Activa | Valida File System Access API, escanea hasta 2 carpetas locales y dispara la carga de playlist | `src/app/components/folder-selector/folder-selector.ts` | `units/seleccion-de-carpetas.md` |
| Reproductor, OSD y grilla | Activa | Reproduce playlist aleatoria con Blob URLs, controles auto-ocultables, banner `AHORA`, atajos y grilla modal `CANAL 01..NN` | `src/app/components/video-player/video-player.ts` | `units/reproductor-y-osd.md` |
| Reloj, clima y ciudad manual | Activa | Muestra watermark `LOCAL TV`, hora en vivo, temperatura con fallback multi-fuente y selector manual persistido | `src/app/components/overlay/overlay.ts` | `units/clima-y-overlay.md` |
| Logging por entorno | Activa | Gatea `console.log`/`debug` según `environment.debugLogs` manteniendo `warn`/`error` | `src/app/services/logger.service.ts` | — |
| Build y despliegue Pages | Activa | Compila SPA Angular 20 y publica a GitHub Pages desde `main` (más espejo manual en `docs/`) | `.github/workflows/deploy.yml`, `package.json` | — (`setup.md`, `decisions.md`) |
| Control de subtítulos | Inactiva | Componente standalone sin importaciones en la app (`README.md` confirma ausencia de subtítulos) | `src/app/components/subtitle-control/subtitle-control.ts` | — (`decisions.md`) |
| Indicador de modo aleatorio | Inactiva | Componente standalone sin importaciones en la app | `src/app/components/random-mode-indicator/random-mode-indicator.ts` | — (`decisions.md`) |
| Servicio de YouTube / Invidious | Inactiva | Servicio HTTP sin referencias en componentes activos | `src/app/services/youtube.service.ts` | — (`decisions.md`) |
