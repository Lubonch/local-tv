---
node: unknowns
kind: unknowns
read_when: identificar límites de evidencia, aspectos no verificados en ejecución real o definiciones pendientes
generatedAt: '2026-12-20T20:16:43.245Z'
pluginVersion: '0.43.0'
skillVersion: '2.3'
---

# Límites de evidencia e incógnitas

- **Ejecución real de la suite Karma/Jasmine en este entorno (`desconocido`)**: la generación del seed se basó en inspección estática del código y de las specs unitarias (`*.spec.ts`) sin ejecutar `ng test` en un navegador Chromium real dentro de este paquete de discovery.
- **Comportamiento en navegadores reales con `volume > 100` (`inferido`, confianza alta)**: `VideoPlayerComponent.applyVolume()` asigna `this.volume / 100` a `HTMLVideoElement.volume` mientras el slider permite `0..400` (`src/app/components/video-player/video-player.ts`, `src/app/components/volume-control/volume-control.html`); la especificación HTML lanza `IndexSizeError` fuera de `[0, 1]`, pero no se verificó en navegador vivo si esto genera excepciones no capturadas al superar `100%`.
- **Estado futuro del espejo manual en `docs/` (`desconocido`)**: el repositorio mantiene tanto `.github/workflows/deploy.yml` (que despliega `./dist/local-tv/browser`) como el espejo manual `docs/` mediante `npm run deploy` (`rm -rf docs`); resta decisión del owner sobre si actualizar `npm run deploy` o retirar el espejo en `docs/` para eliminar la colisión con `docs/technical-discovery/`.
- **Destino del código histórico inactivo (`desconocido`)**: `subtitle-control`, `random-mode-indicator`, `youtube.service.ts`, `app.module.ts` y `app-routing.module.ts` permanecen en `src/app/` sin uso; no está documentado si se eliminarán o se retomarán en futuras ramas.
- **Límites de cuota y disponibilidad en vivo de APIs públicas de clima/IP (`desconocido`)**: Open-Meteo, `wttr.in`, `get.geojs.io`, `ipwho.is` y BigDataCloud se consumen sin API key; sus políticas de rate-limit o disponibilidad en producción no están fijadas en el repositorio.
