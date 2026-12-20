---
node: decisions
kind: decisions
read_when: revisar reglas de negocio, contratos críticos, riesgos técnicos, deuda y acoplamientos antes de modificar código
generatedAt: '2026-12-20T20:16:43.245Z'
pluginVersion: '0.43.0'
skillVersion: '2.3'
---

# Decisiones, reglas, riesgos y acoplamientos

## Riesgo operativo crítico: colisión `docs/technical-discovery/` vs `npm run deploy`

- **Hecho (`observado`)**: el script `deploy` en `package.json` ejecuta `ng build --configuration production --base-href /local-tv/ && rm -rf docs && mkdir docs && cp -r dist/local-tv/browser/. docs/`.
- **Impacto**: el despliegue oficial en `.github/workflows/deploy.yml` publica `./dist/local-tv/browser` directamente y **no** toca `docs/`, pero ejecutar `npm run deploy` localmente **eliminará `docs/technical-discovery/`** porque borra recursivamente todo `docs/`.
- **Regla operativa**: no ejecutar `npm run deploy` sin resguardar `docs/technical-discovery/` o actualizar previamente el script en un cambio aprobado (por ejemplo, copiando solo los archivos compilados o migrando el espejo fuera de `docs/`).

## Reglas de negocio y contratos vigentes

1. **Selección por sesión sin restauración automática** (`observado` en `src/app/components/folder-selector/folder-selector.ts`): aunque `StorageService` escribe y limpia handles en `IndexedDB` (`LocalTVDB`), `ngOnInit()` y `tryLoadSavedFolders()` no restauran carpetas entre recargas; la app siempre parte desde `SIN SEÑAL`.
2. **Aislamiento de teclado entre reproductor, grilla y selector de ciudad** (`observado` en `src/app/components/video-player/video-player.ts`, `src/app/components/channel-grid/channel-grid.ts`, `src/app/components/overlay/overlay.ts`): el contenedor del reproductor escucha `keydown`; tanto la grilla modal como el selector de ciudad interceptan y detienen eventos para evitar disparos accidentales de seek, pausa o pantalla completa.
3. **Detección zoneless manual** (`observado` en `src/app/app.config.ts` y componentes): al usar `provideZonelessChangeDetection()`, temporizadores y callbacks asíncronos invocan `ChangeDetectorRef.markForCheck()` o `detectChanges()` explícitamente. Omitirlo provoca UI congelada en cambios de estado diferidos.
4. **Clima sin API keys y degradación controlada** (`observado` en `src/app/services/weather.service.ts` y `src/app/components/overlay/overlay.ts`): la temperatura centinela `999` o `isFallback: true` se muestra siempre como `--°`; el fallo de geocodificación inversa (BigDataCloud) nunca invalida una temperatura válida.

## Deuda técnica y peculiaridades conocidas

- **Control de volumen `0..400` y reseteo en `loadNextVideo()`** (`observado` en `src/app/components/video-player/video-player.ts` y `src/app/components/volume-control/volume-control.html`): el slider y los atajos `↑`/`↓` permiten `0..400`, pero `applyVolume()` asigna `this.volume / 100` directamente a `HTMLVideoElement.volume` (acotado por estándar DOM a `[0..1]`, sin Web Audio API) y `loadNextVideo()` restablece el volumen a `100` al cambiar de pista. Además `VideoPlayerComponent` inyecta `StorageService` sin usarlo y persiste en `localStorage` bajo `video-volume` / `video-muted` (claves distintas a `local_tv_volume` en `StorageService`).
- **Código histórico inactivo** (`observado` en `src/app/app.ts` y `src/app/components/video-player/video-player.ts`): `src/app/components/subtitle-control/`, `src/app/components/random-mode-indicator/`, `src/app/services/youtube.service.ts`, `src/app/app.module.ts` y `src/app/app-routing.module.ts` no están referenciados en el grafo activo y quedan excluidos de las specs baseline (`aspec/specs/`).
- **Preload incompleto** (`observado` en `src/app/components/video-player/video-player.ts`): `preloadNextVideo()` guarda referencia a `this.nextVideo` pero no precarga ni crea Blob URL anticipado; la reproducción aleatoria se resuelve en `getNextVideo()`.
