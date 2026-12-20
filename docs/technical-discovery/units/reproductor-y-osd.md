---
node: units/reproductor-y-osd
kind: dossier
read_when: preguntas sobre la playlist aleatoria, reproducción de video, controles OSD, banner AHORA, barra de progreso, volumen, atajos o grilla de canales
covers: [video-player, playlist, channel-grid, osd, keyboard-shortcuts]
sources: ["src/app/components/video-player/**", "src/app/components/channel-grid/**", "src/app/components/video-info-overlay/**", "src/app/components/video-progress-bar/**", "src/app/components/volume-control/**", "src/app/services/playlist.service.*"]
sourcesSha: '2e3ec471e181ff8a93f8e4eeaad33cec77131618f7215b905ffe384efef9e454'
generatedAt: '2026-12-20T20:16:43.245Z'
pluginVersion: '0.43.0'
skillVersion: '2.3'
---

# Reproductor, OSD y grilla de canales

## Propósito

Orquesta la reproducción continua aleatoria de archivos locales en `<video>`, la interfaz estilo televisión (controles auto-ocultables, banner `AHORA`, título limpio, barra de progreso, volumen, pantalla completa), los atajos de teclado, la recuperación de errores y la grilla modal de canales (`observado`).

## Recorrido relevante

1. **Playlist (`PlaylistService`)**: `loadPlaylist()` ejecuta Fisher-Yates y emite `playlistLoaded$` de forma asíncrona (`Promise.resolve()`). `getNextVideo()` elige índices aleatorios sin repetir hasta agotar el ciclo y entonces remezcla; `getPreviousVideo()` retrocede en `playedIndices`; `selectVideoByIndex()` mueve el índice elegido al final del historial sin duplicados.
2. **Reproducción (`VideoPlayerComponent`)**: revoca el Blob URL anterior (`URL.revokeObjectURL`) y crea `URL.createObjectURL(video.file)` al cambiar de pista; actualiza `currentTime`/`duration` cada 100 ms; avanza automáticamente en `ended`.
3. **Controles OSD y banner `AHORA`**: controles ocultos por defecto, revelados por puntero/clic/`:focus-visible` y auto-ocultados tras `2500 ms` (suspendido durante drag de progreso, foco visible de teclado o grilla abierta). El banner `AHORA` aparece `~2,5 s` solo cuando se cambia de pista con controles ocultos y se descarta al abrir controles, abrir la grilla o ante error.
4. **Grilla de canales (`ChannelGridComponent`)**: diálogo modal (`role="dialog"`, `aria-modal="true"`) numerado `CANAL 01..NN` con `cleanChannelTitle()` y marcador `ON AIR`. Enfoca el canal actual al abrir, usa roving `tabindex` con flechas/`Home`/`End` y trampa de `Tab`, cierra con `Escape`/backdrop/botón devolviendo foco al disparador, y evita recargar si se elige el canal ya en emisión.

## Reglas, contratos y riesgos

- **Errores y H.265**: `loadeddata` con `videoWidth === 0 || videoHeight === 0` diagnostica H.265 sin auto-skip; `error` programa auto-skip a los `4000 ms` si `errorCount < 3` y se detiene al llegar a `3` errores consecutivos (una carga válida reinicia `errorCount = 0`).
- **Aislamiento de atajos**: `onKeyPress()` ignora eventos cuando `showChannelGrid` está activo (salvo `Escape`) o cuando el target está dentro de `input, textarea, select, .city-selector, app-overlay .city-panel`.
- **Peculiaridad de volumen (deuda)**: el slider y `↑`/`↓` permiten `0..400`, `applyVolume()` asigna `volume / 100` a `video.volume`, y `loadNextVideo()` restablece el volumen a `100` sobrescribiendo el valor guardado en `localStorage` (`video-volume`).

## Paths clave

| Path | Rol |
| --- | --- |
| `src/app/services/playlist.service.ts` | Mezcla aleatoria por ciclo, historial y selección por índice |
| `src/app/components/video-player/video-player.ts` | Reproducción, Blob URLs, OSD auto-hide, banner, atajos, volumen y errores |
| `src/app/components/channel-grid/channel-grid.ts` | Diálogo modal de canales, roving `tabindex` y helpers de título/número |
| `src/app/components/video-progress-bar/video-progress-bar.ts` | Seek por puntero y slider accesible por teclado |
| `src/app/components/volume-control/volume-control.ts` | Botones de volumen/silencio y slider desplegable |
| `src/app/components/video-info-overlay/video-info-overlay.ts` | Nombre del video sin su última extensión |
