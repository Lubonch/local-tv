---
node: integrations
kind: integrations
read_when: conocer las APIs externas, APIs del navegador y pipelines externos de los que depende Local TV
generatedAt: '2026-12-20T20:16:43.245Z'
pluginVersion: '0.43.0'
skillVersion: '2.3'
---

# Integraciones externas y APIs del navegador

Todas las integraciones de red son públicas, sin API keys ni credenciales (`observado` en `src/app/services/weather.service.ts` y `.github/workflows/deploy.yml`).

## APIs HTTP externas (activas)

| Servicio | Endpoint / propósito | Timeout | Rol y fallback | Referencia |
| --- | --- | --- | --- | --- |
| **Open-Meteo Forecast** | `https://api.open-meteo.com/v1/forecast` (`temperature_2m`, `apparent_temperature`, `weather_code`) | 8 s | Fuente primaria de clima; si falla, cae a `wttr.in` | `src/app/services/weather.service.ts` |
| **wttr.in** | `https://wttr.in/<lat>,<lon>?format=j1&lang=es` | 8 s | Respaldo de clima sin código WMO (`weatherCode: -1`); si falla, pasa a `--°` | `src/app/services/weather.service.ts` |
| **GeoJS** | `https://get.geojs.io/v1/ip/geo.json` | 5 s | Ubicación aproximada por IP primaria cuando geolocalización tarda >300 ms o falla | `src/app/services/weather.service.ts` |
| **ipwho.is** | `https://ipwho.is/` | 5 s | Ubicación aproximada por IP de respaldo si GeoJS falla | `src/app/services/weather.service.ts` |
| **BigDataCloud** | `https://api.bigdatacloud.net/data/reverse-geocode-client` (`localityLanguage=es`) | 4 s | Geocodificación inversa en paralelo con Open-Meteo; nunca bloquea ni invalida el clima | `src/app/services/weather.service.ts` |
| **Open-Meteo Geocoding** | `https://geocoding-api.open-meteo.com/v1/search` (`count=5`, `language=es`) | 6 s | Búsqueda del selector manual de ciudad (debounce 300 ms en UI) | `src/app/services/weather.service.ts`, `src/app/components/overlay/overlay.ts` |

## APIs del navegador

| API | Uso | Restricción / degradación | Referencia |
| --- | --- | --- | --- |
| **File System Access API** | `window.showDirectoryPicker({ mode: 'read' })` y recorrido recursivo de handles | Requiere Chromium + contexto seguro; sin soporte muestra alerta `SIN SEÑAL` | `src/app/services/file-system.service.ts` |
| **Geolocation API** | `navigator.geolocation.getCurrentPosition` (`timeout: 4500`, `maximumAge: 300000`) | Compite con IP tras 300 ms de gracia; si llega luego de IP, mejora la lectura | `src/app/services/weather.service.ts` |
| **Blob URLs (`URL.createObjectURL` / `revokeObjectURL`)** | Reproducción local de `File` en `<video>` | Se revoca el Blob URL anterior en cada cambio de pista o salida | `src/app/components/video-player/video-player.ts` |
| **Fullscreen API** | `videoContainer.requestFullscreen()` vía tecla `F` | Solo fallo logueado en consola si el navegador la rechaza | `src/app/components/video-player/video-player.ts` |
| **Web Storage (`localStorage`) e `IndexedDB`** | Persistencia de ciudad manual, volumen/silencio y handles (`LocalTVDB`) | Manejo defensivo con `try/catch` en ciudad manual e IndexedDB | `src/app/services/weather.service.ts`, `src/app/components/video-player/video-player.ts`, `src/app/services/storage.service.ts` |

## Integraciones externas inactivas o de CI/CD

- **GitHub Actions → GitHub Pages** (`observado` en `.github/workflows/deploy.yml`): al hacer push a `main`, corre Node 20, `npm ci`, `npm run build:prod` y publica `./dist/local-tv/browser`.
- **Invidious API (`src/app/services/youtube.service.ts`)**: código inactivo no referenciado por ningún componente ni servicio activo (`observado`).
