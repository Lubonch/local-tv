---
node: overview
kind: overview
read_when: entender el propósito, la arquitectura general, los componentes activos y los flujos principales de Local TV
generatedAt: '2026-12-20T20:16:43.245Z'
pluginVersion: '0.43.0'
skillVersion: '2.3'
---

# Visión general — Local TV

## Propósito y arquetipo

- **Arquetipo**: SPA estática Angular 20 (componentes standalone, detección de cambios zoneless con `provideZonelessChangeDetection()`, sin backend propio) (`observado` en `src/main.ts`, `src/app/app.config.ts`, `package.json`).
- **Propósito**: convertir una o dos carpetas locales de video del usuario en un canal personal con reproducción aleatoria continua, estética OSD de televisión (marca de agua `LOCAL TV`, controles auto-ocultables, banner `AHORA`, grilla de canales `GRILLA / CANALES`) y rótulo de reloj y temperatura (`observado` en `src/app/app.html`, `README.md`).

## Punto de entrada y composición

1. `src/index.html` carga `<app-root>` en español (`lang="es"`) con `<noscript>` de respaldo.
2. `src/main.ts` inicia `App` (`src/app/app.ts`) con `appConfig` (`src/app/app.config.ts`: listeners globales de error, zoneless, router vacío en `src/app/app.routes.ts` y `provideHttpClient()`).
3. `App` (`src/app/app.ts` / `src/app/app.html`) alterna únicamente dos pantallas raíz según `PlaylistService.playlistLoaded$`:
   - `FolderSelectorComponent` (`showFolderSelector = true` al inicio).
   - `VideoPlayerComponent` (`showFolderSelector = false` una vez cargada la playlist).

## Recorridos principales

1. **Sintonía local**: `FolderSelectorComponent` valida `showDirectoryPicker`, escanea recursivamente hasta 2 carpetas mediante `FileSystemService` y carga la lista en `PlaylistService` (`units/seleccion-de-carpetas.md`).
2. **Reproducción y OSD**: `VideoPlayerComponent` reproduce archivos vía Blob URLs, coordina barra de progreso (`VideoProgressBarComponent`), volumen (`VolumeControlComponent`), nombre del video (`VideoInfoOverlayComponent`), banner `AHORA`, atajos de teclado y grilla modal (`ChannelGridComponent`) (`units/reproductor-y-osd.md`).
3. **Reloj y clima en vivo**: `OverlayComponent` (montado dentro de `VideoPlayerComponent`) muestra `LOCAL TV`, hora en vivo (`ClockService`), temperatura/ícono (`WeatherService` + `WeatherIconComponent`) y selector manual de ciudad ante indisponibilidad o selección previa (`units/clima-y-overlay.md`).

## Estado del código

- Existen componentes y servicios históricos sin cablear en la aplicación activa (`subtitle-control`, `random-mode-indicator`, `youtube.service.ts`, archivos vacíos `app.module.ts` y `app-routing.module.ts`); ver `decisions.md` y `units/_map.md`.
