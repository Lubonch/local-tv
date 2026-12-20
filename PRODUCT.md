# Product Context - Local TV

> **This file is EXTENSIBLE and will never be replaced by @ancleto/spec**

## Project Type

- Single Page Application (SPA) estática del lado del cliente que convierte una o dos carpetas locales de videos en un canal de televisión personal con reproducción aleatoria continua, OSD estilo TV, grilla de canales y rótulo de reloj y clima.
- Sin backend propio ni subida de archivos: toda la lectura y reproducción de video ocurre localmente en el navegador mediante la File System Access API.

---

## Tech Stack

- **Runtime (build/dev)**: Node.js 20+ y npm
- **Language**: TypeScript `~5.9.2` (`strict: true`)
- **Framework**: Angular `^20.3.0` (standalone components, `provideZonelessChangeDetection()`, `@angular/build:application`)
- **State / Async**: RxJS `~7.8.0` (`BehaviorSubject`)
- **Testing**: Karma `~6.4.0` + Jasmine `~5.9.0` (`@angular/build:karma`)
- **Hosting / CI/CD**: GitHub Actions (`.github/workflows/deploy.yml`) → GitHub Pages (`https://lubonch.github.io/local-tv/`)

---

## AI Memory (.ancleto/memory.db)

- **Repository App ID**: `ancleto.local-tv`
- **Scope**: `project:local-tv`

> Contrato de uso y recuperación: ver `LOCKED: memory-protocol` en `AGENTS.md`.

---

## Project Structure

```text
src/
  index.html                     # Entrada HTML (lang="es", <noscript>)
  main.ts                        # Bootstrap standalone
  styles.css                     # Tokens globales y estilos OSD / selector de ciudad
  environments/                  # environment.ts / environment.development.ts
  app/
    app.ts / app.html            # Shell raíz: FolderSelectorComponent <-> VideoPlayerComponent
    app.config.ts                # Zoneless change detection, router, HttpClient
    components/
      folder-selector/           # Pantalla de sintonía y escaneo de hasta 2 carpetas
      video-player/              # Reproductor, controles OSD, banner AHORA y atajos
      channel-grid/              # Grilla modal OSD de canales (CANAL 01..NN / ON AIR)
      overlay/                   # Watermark LOCAL TV, reloj, temperatura y selector manual de ciudad
      video-info-overlay/        # Título del video sin extensión en controles
      video-progress-bar/        # Barra de progreso interactiva y accesible
      volume-control/            # Control de volumen/silencio
      weather-icon/              # Íconos SVG WMO monocromáticos
      subtitle-control/          # (Inactivo / no cableado en la app actual)
      random-mode-indicator/     # (Inactivo / no cableado en la app actual)
    services/
      file-system.service.ts     # File System Access API y escaneo recursivo
      playlist.service.ts        # Mezcla aleatoria sin repetición por ciclo e historial
      clock.service.ts           # Reloj en tiempo real (intervalo 1 s)
      weather.service.ts         # Clima (Open-Meteo + wttr.in, carrera geoloc/IP y ciudad manual)
      storage.service.ts         # IndexedDB handles (guardado/borrado sin restauración automática)
      logger.service.ts          # Logs condicionales por entorno
      youtube.service.ts         # (Inactivo / no cableado en la app actual)
public/                          # Assets estáticos (.nojekyll, favicon.ico)
docs/                            # Espejo del build estático de GitHub Pages + technical-discovery/
aspec/
  specs/                         # Especificaciones canónicas por capacidad
  changes/                       # Propuestas y cambios activos
.github/workflows/deploy.yml     # Deploy automático a GitHub Pages desde main
```

---

## Critical Files & Guardrails

**Tener especial cuidado al modificar:**

- `src/app/services/weather.service.ts` y `src/app/components/overlay/overlay.ts`: carrera geolocalización/IP, timeouts, fallback a `--°` y aislamiento de teclado en el selector manual de ciudad.
- `src/app/components/video-player/video-player.ts` y `src/app/components/channel-grid/channel-grid.ts`: coordinación entre auto-ocultamiento de controles, banner `AHORA`, foco visible y atajos de teclado.
- `package.json` (`deploy`) y `docs/`: **riesgo conocido de colisión** — `npm run deploy` ejecuta `rm -rf docs && mkdir docs && cp -r dist/local-tv/browser/. docs/`, lo que borraría `docs/technical-discovery/` si se ejecuta sin resguardo o ajuste previo del script.
- `.github/workflows/deploy.yml`: publica `./dist/local-tv/browser` con `--base-href /local-tv/`.

**Evitar:**

- Reintroducir claves o APIs de clima pagas (el producto depende de APIs públicas gratuitas sin API keys: Open-Meteo, wttr.in, get.geojs.io, ipwho.is, BigDataCloud).
- Restaurar automáticamente handles de carpetas entre sesiones sin un cambio especificado (el comportamiento vigente inicia siempre en `SIN SEÑAL`).
- Asumir soporte de subtítulos o playlists de YouTube a partir de los archivos inactivos en `src/`.

---

## Project Commands

- `npm start` → Servidor de desarrollo (`ng serve` en `http://localhost:4200`)
- `npm run build` → Build de producción en `dist/local-tv/browser`
- `npm run build:prod` → Build de producción con `--base-href /local-tv/` (usado por CI/Pages)
- `npm run deploy` → Build de producción y copia a `docs/` (**ADVERTENCIA**: ejecuta `rm -rf docs` y borra `docs/technical-discovery/` si no se resguarda)
- `npm run serve:prod` → Sirve `dist/local-tv/browser` en `http://localhost:8080`
- `npm test` → Suite Karma + Jasmine en modo watch
- `npx ng test --watch=false --browsers=ChromeHeadless` → Corrida única headless de tests unitarios
- `aspec specs check` → Valida keywords canónicos en `aspec/specs/` (y con `--change <slug>` en deltas)
- `ancleto discovery --check` → Verifica el estado del technical seed (`docs/technical-discovery/`)
