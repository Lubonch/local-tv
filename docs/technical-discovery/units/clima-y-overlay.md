---
node: units/clima-y-overlay
kind: dossier
read_when: preguntas sobre el reloj en vivo, la obtención de clima, la carrera geolocalización/IP, los fallbacks o el selector manual de ciudad
covers: [overlay, clock, weather, geolocation, ip-fallback, manual-city]
sources: ["src/app/components/overlay/**", "src/app/components/weather-icon/**", "src/app/services/clock.service.ts", "src/app/services/weather.service.*"]
sourcesSha: '2e3ec471e181ff8a93f8e4eeaad33cec77131618f7215b905ffe384efef9e454'
generatedAt: '2026-12-20T20:16:43.245Z'
pluginVersion: '0.43.0'
skillVersion: '2.3'
---

# Reloj, clima y selector manual de ciudad

## Propósito

Renderiza la marca de agua `LOCAL TV`, el reloj local en tiempo real (`HH:MM` + emoji festivo), la temperatura con ícono SVG monocromático y un selector manual de ciudad resiliente cuando fallan la ubicación automática o las APIs de clima (`observado`).

## Recorrido relevante

1. **Reloj (`ClockService` + `OverlayComponent`)**: intervalo de 1 s que emite `Date`; el rótulo `tv-label` muestra `HH:MM` (24 h), antepone `🎄` (24–25 dic) o `🎆` (31 dic–1 ene) y actualiza `aria-label`.
2. **Resolución de ubicación (`WeatherService.updateWeather()`)**:
   - Si existe ciudad manual válida en `localStorage` (`local_tv_manual_city`), usa sus coordenadas y etiqueta directamente (sin geolocalización, IP ni geocodificación inversa).
   - Sin ciudad manual, solicita `navigator.geolocation.getCurrentPosition` (timeout `4500 ms`). Si no resuelve en `300 ms` de gracia (o falla/es denegada), lanza en carrera `get.geojs.io` → `ipwho.is` (timeout `5000 ms` c/u). Si IP responde primero y luego llega geolocalización precisa para el mismo `locationRequestId`, refresca el clima automáticamente.
3. **Proveedores de clima (`loadWeatherForLocation()`)**:
   - Primaria: Open-Meteo (`8000 ms`) en paralelo con BigDataCloud (`4000 ms`, no bloqueante).
   - Respaldo: `wttr.in` (`8000 ms`, emite `weatherCode: -1` ocultando el ícono SVG).
   - Fallback final: publica `isFallback: true` y `temperature: 999` (renderizado como `--°`), `weatherUnavailable = true` y `weatherIssue` (`'no-location'` o `'weather-unavailable'`).
4. **Selector manual de ciudad (`OverlayComponent`)**: se abre automáticamente cuando `weatherUnavailable$` cambia a `true` y queda accesible vía botón mientras falte clima o haya ciudad manual. Busca hasta 5 ciudades con debounce de `300 ms` en Open-Meteo Geocoding, guarda con `applyManualCity()` y limpia con `clearManualCity()`.

## Reglas, contratos y riesgos

- **Control de concurrencia**: `locationRequestId`, `weatherRequestId` y `searchSeq` descartan respuestas tardías o fuera de orden para evitar pisar la ciudad manual elegida por el usuario.
- **Coherencia de hints**: con ciudad manual activa, el panel muestra `Usando: <ciudad>` y `QUITAR CIUDAD GUARDADA`, ocultando siempre los avisos de `no-location` / `weather-unavailable` (verificado en `src/app/components/overlay/overlay.spec.ts`).
- **Aislamiento de teclado**: `onSelectorKeydown` y `onCityInputKeydown` ejecutan `stopPropagation()` para no disparar atajos del reproductor; al cerrar o seleccionar, el foco regresa al disparador o al contenedor del video.

## Paths clave

| Path | Rol |
| --- | --- |
| `src/app/services/weather.service.ts` | Carrera geolocalización/IP, Open-Meteo/wttr.in/BigDataCloud, búsqueda y `localStorage` |
| `src/app/components/overlay/overlay.ts` | Rótulo TV, apertura/foco del selector de ciudad, debounce y navegación por teclado |
| `src/app/components/overlay/overlay.html` | Watermark `LOCAL TV`, panel de ciudad y `tv-label` accesible |
| `src/app/services/clock.service.ts` | Tick de reloj cada 1 segundo y formateo `HH:MM` |
| `src/app/components/weather-icon/weather-icon.ts` | Mapeo de códigos WMO a SVG monocromático |
| `src/app/services/weather.service.spec.ts` | Pruebas de carrera geoloc/IP, fallbacks y persistencia de ciudad manual |
| `src/app/components/overlay/overlay.spec.ts` | Pruebas de visibilidad de hints con ciudad manual |
