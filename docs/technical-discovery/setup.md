---
node: setup
kind: setup
read_when: preparar el entorno, ejecutar comandos de desarrollo, build, tests o despliegue
generatedAt: '2026-12-20T20:16:43.245Z'
pluginVersion: '0.43.0'
skillVersion: '2.3'
---

# Setup

## Requisitos de entorno

- Node.js 20+ y npm (`declarado` en `README.md` y `.github/workflows/deploy.yml`).
- Navegador basado en Chromium en contexto seguro (`https://` o `http://localhost:4200`) para la File System Access API y geolocalización (`declarado` en `README.md`, `observado` en `src/app/services/file-system.service.ts`).

## Comandos principales

| Objetivo | Comando | Fuente |
| --- | --- | --- |
| Instalar dependencias | `npm ci` (CI) / `npm install` (local) | `.github/workflows/deploy.yml`, `README.md` |
| Servidor de desarrollo | `npm start` (`ng serve` en `http://localhost:4200`) | `package.json`, `angular.json` |
| Build de producción local | `npm run build` (`dist/local-tv/browser`) | `package.json`, `angular.json` |
| Build de producción para GitHub Pages | `npm run build:prod` (`--base-href /local-tv/`) | `package.json`, `.github/workflows/deploy.yml` |
| Espejo manual en `docs/` | `npm run deploy` (limpia `docs/` preservando `docs/technical-discovery/`) | `package.json` |
| Servir build de producción local | `npm run serve:prod` (`http-server` en puerto 8080) | `package.json` |
| Pruebas unitarias (watch) | `npm test` (`ng test`, Karma + Jasmine) | `package.json`, `angular.json` |
| Pruebas unitarias (una corrida headless) | `npx ng test --watch=false --browsers=ChromeHeadless` | `README.md` |
| Validar specs Ancleto | `aspec specs check` | `AGENTS.md` |
| Verificar frescura del seed | `ancleto discovery --check` | `AGENTS.md` |

## Entornos, configuración y variables

- No existen variables de entorno ni API keys secretas requeridas (`observado` en `src/environments/environment.ts`, `src/environments/environment.development.ts` y `src/app/services/weather.service.ts`).
- `src/environments/environment.ts` (producción): `production: true`, `weatherUpdateInterval: 3600000` (1 hora), `weatherApiUrl`, `debugLogs: false`.
- `src/environments/environment.development.ts` (desarrollo): `production: false`, `weatherUpdateInterval: 3600000`, `weatherApiUrl`.
- `angular.json` aplica budgets de producción (`initial`: warning 600 kB / error 1 MB; `anyComponentStyle`: warning 4 kB / error 8 kB) y copia `public/` (incluyendo `.nojekyll` y `favicon.ico`) a la salida.
- Persistencia en el navegador (claves sin secretos): `localStorage` (`local_tv_manual_city`, `video-volume`, `video-muted`) e `IndexedDB` (`LocalTVDB` / store `handles`, guardado sin restauración al iniciar).
