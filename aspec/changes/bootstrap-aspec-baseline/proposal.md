# Proposal: Baseline Ancleto (aspec) specs para Local TV

## Problem

El repositorio `local-tv` no contaba con especificaciones canónicas en `aspec/specs/`, cambios previos en `aspec/changes/`, ni scaffolding de Ancleto (`AGENTS.md`, `PRODUCT.md`, `.ancletorc`). Además, **este repositorio no poseía technical seed (`docs/technical-discovery/`)**; la carpeta `docs/` existente correspondía exclusivamente al espejo del build estático de producción para GitHub Pages.

Sin un baseline de especificaciones que documente el comportamiento real ya desplegado en `main`, cualquier cambio futuro (rediseños, fixes de clima, mejoras de reproductor o nuevos modos) carece de contrato verificable contra el cual redactar deltas, detectar regresiones o validar criterios de aceptación con `aspec`.

## Proposed change

Crear una propuesta baseline en `aspec/changes/bootstrap-aspec-baseline/` con seis delta specs (`## ADDED Requirements`) que capturen de forma fiel y verificable todas las capacidades efectivamente activas en `local-tv`, derivadas directamente del código fuente y pruebas existentes en `main`:

1. **`folder-selection-and-scanning`**: verificación de File System Access API, pantalla de sintonía (`SIN SEÑAL` / `SINTONIZANDO…` / `EN SINTONÍA`), selección por sesión de hasta dos carpetas, escaneo recursivo tolerante a fallos y transición al reproductor.
2. **`playlist-and-playback`**: mezcla aleatoria continua sin repetición por ciclo, historial de reproducción y salto por índice, gestión de Blob URLs, barra de progreso con seek por mouse y teclado, volumen/silencio persistido, atajos de teclado, detección de códec H.265 sin dimensiones y recuperación automática de errores.
3. **`tv-osd-and-channel-banner`**: watermark `LOCAL TV`, OSD de controles con auto-ocultamiento (2,5 s) y pausas por interacción/foco, título del video sin extensión, indicador `SINTONIZANDO…` y banner transitorio `AHORA` al cambiar de canal.
4. **`channel-grid-osd`**: diálogo modal `GRILLA / CANALES`, listado numerado `CANAL 01..NN`, marcador `ON AIR`, bloqueo de atajos del reproductor mientras está abierta, navegación completa por teclado (roving `tabindex` y trampa de `Tab`) y restauración de foco.
5. **`clock-and-weather-overlay`**: reloj en vivo `HH:MM` con emojis festivos estacionales, actualización horaria del clima, resolución jerárquica de ubicación (ciudad manual guardada → carrera geolocalización/IP con mejora tardía), cadena de proveedores (Open-Meteo → wttr.in → fallback `--°`), geocodificación inversa no bloqueante (BigDataCloud) y selector manual de ciudad con búsqueda debounced y persistencia en `localStorage`.
6. **`static-build-and-deployment`**: aplicación Angular 20 standalone zoneless con aviso `<noscript>`, despliegue automático a GitHub Pages desde `main`, espejo manual a `docs/` mediante `npm run deploy` y ejecución de tests unitarios con Karma/Jasmine.

Una vez revisada y aprobada esta propuesta (ítem 133), los deltas se sincronizan a `aspec/specs/` mediante `ancleto-sync-specs` (sin modificar código de producción) y se inicializa el scaffolding raíz completo de Ancleto (`AGENTS.md`, `PRODUCT.md`, `.ancletorc` y el technical seed en `docs/technical-discovery/`).

## Scope

### In scope

- Documentar como delta specs (`## ADDED Requirements`) el comportamiento real y actualmente activo en `src/`, `package.json`, `angular.json` y `.github/workflows/deploy.yml`, y promoverlos a `aspec/specs/` mediante `ancleto-sync-specs`.
- Inicializar el scaffolding raíz de Ancleto aprobado por el owner: `AGENTS.md` (con `LOCKED: artifacts-language`), `PRODUCT.md`, `.ancletorc` (excluyendo los archivos del espejo estático de GitHub Pages en `docs/`) y el technical seed en `docs/technical-discovery/`.
- Definir el plan de tareas (`tasks.md`) para sincronizar a `aspec/specs/`, crear el scaffolding raíz y verificar conformidad de keywords y estado del seed antes de archivar.
- Registrar decisiones arquitectónicas de taxonomía, idioma, exclusión de código inactivo y scaffolding en `## Decisiones`.

### Out of scope

- Modificar código de producción en `src/`, estilos, scripts de build/deploy en `package.json` (`npm run deploy`), build estático en `docs/` o workflows de CI/CD.
- Especificar componentes o servicios presentes en el repositorio pero no cableados ni expuestos en la aplicación activa (`src/app/components/subtitle-control/`, `src/app/components/random-mode-indicator/`, `src/app/services/youtube.service.ts`, archivos vacíos `src/app/app.module.ts` y `src/app/app-routing.module.ts`).
- Corregir anomalías técnicas existentes detectadas durante el relevamiento (por ejemplo, el rango `0..400` del control de volumen frente al límite `[0..1]` de `HTMLVideoElement.volume` o el reseteo a `100` en `loadNextVideo()`), las cuales deben tratarse en cambios funcionales separados.
- Realizar push de ramas, abrir Pull Requests o interactuar con GitHub.

## Risks

- **Colisión entre `docs/technical-discovery/` y `npm run deploy`**: el script `deploy` en `package.json` ejecuta `rm -rf docs && mkdir docs && cp -r dist/local-tv/browser/. docs/`, lo cual eliminaría `docs/technical-discovery/` si se corre `npm run deploy` manualmente sin antes ajustar el script o reubicar el espejo estático; mitigación: dejar la advertencia explícita en `AGENTS.md`, `PRODUCT.md`, `docs/technical-discovery/decisions.md` y el reporte final sin alterar `package.json` en este cambio.
- **Confusión entre código inactivo y funcionalidades vigentes**: existen archivos históricos (`subtitle-control`, `random-mode-indicator`, `youtube.service.ts`) que no están importados en el árbol activo; mitigación: excluirlos explícitamente de las specs baseline y registrarlos en `Out of scope` y `## Decisiones` para evitar especificar comportamiento inexistente.
- **Comportamientos peculiares heredados en el reproductor de volumen**: el slider y los atajos permiten valores `0..400`, `applyVolume()` asigna `volume / 100` a `HTMLVideoElement.volume` (que en navegadores exige `[0..1]`) y `loadNextVideo()` restablece el volumen a `100`; mitigación: documentar el comportamiento observado sin inventar una amplificación Web Audio inexistente y dejarlo señalado como hallazgo para un futuro fix dedicado.
- **Mantenimiento del espejo en `docs/` vs exclusiones de discovery**: los archivos compilados en `docs/` (`index.html`, `main-*.js`, `styles-*.css`, `favicon.ico`, `.nojekyll`) no deben contaminar los packs ni el hash del seed; mitigación: declarar patrones de exclusión explícitos en `.ancletorc` (`discovery.exclude`) sin interferir con `docs/technical-discovery/`.

## Decisiones

- **memory_key:** aspec-baseline-taxonomy
  **Elección:** Organizar el baseline en 6 capacidades cohesivas orientadas a dominio (`folder-selection-and-scanning`, `playlist-and-playback`, `tv-osd-and-channel-banner`, `channel-grid-osd`, `clock-and-weather-overlay`, `static-build-and-deployment`).
  **Descartado:** Una única spec monolítica (`local-tv`) o una spec 1:1 por cada componente/servicio Angular.
  **Justificación:** Agrupa los requisitos por fronteras de comportamiento observables por el usuario y facilita futuros deltas acotados sin acoplar las specs a refactors internos de componentes. Aprobada por el owner en el ítem 133.
  **Refs:** `src/app/app.ts`, `src/app/components/folder-selector/folder-selector.ts`, `src/app/components/video-player/video-player.ts`, `src/app/components/channel-grid/channel-grid.ts`, `src/app/components/overlay/overlay.ts`, `src/app/services/weather.service.ts`, `.github/workflows/deploy.yml`
  **Estado:** aprobado

- **memory_key:** aspec-artifacts-language
  **Elección:** Redactar la prosa de los artifacts en español manteniendo literales en inglés todos los nombres de archivos/directorios y los keywords canónicos de spec (`## ADDED Requirements`, `### Requirement:`, `The system SHALL`, `#### Scenario:`, `**WHEN**`, `**THEN**`, `**AND**`).
  **Descartado:** Redactar toda la prosa en inglés o traducir encabezados/keywords al español.
  **Justificación:** Coincide con el idioma de la interfaz, tests y documentación (`README.md`) de `local-tv`, y cumple el contrato `LOCKED: artifacts-language` validado por `aspec specs check`. Aprobada por el owner en el ítem 133.
  **Refs:** `README.md`, `src/index.html`, `src/app/services/weather.service.spec.ts`, `src/app/components/overlay/overlay.spec.ts`
  **Estado:** aprobado

- **memory_key:** aspec-dormant-code-exclusion
  **Elección:** Excluir del baseline de especificaciones los artefactos de código no cableados en la aplicación activa (`subtitle-control`, `random-mode-indicator`, `youtube.service.ts`, `app.module.ts`, `app-routing.module.ts`) y la restauración inactiva de handles en `StorageService`.
  **Descartado:** Especificar esos archivos como capacidades vigentes de `local-tv`.
  **Justificación:** Las specs deben reflejar exclusivamente comportamiento real observable y desplegado; `README.md` y `src/app/app.ts` confirman que ni subtítulos, ni YouTube, ni la restauración entre sesiones de carpetas forman parte del producto actual. Aprobada por el owner en el ítem 133.
  **Refs:** `README.md`, `src/app/app.ts`, `src/app/components/folder-selector/folder-selector.ts`, `src/app/components/subtitle-control/subtitle-control.ts`, `src/app/components/random-mode-indicator/random-mode-indicator.ts`, `src/app/services/youtube.service.ts`, `src/app/services/storage.service.ts`
  **Estado:** aprobado

- **memory_key:** aspec-baseline-sync-strategy
  **Elección:** Crear todas las capacidades como delta specs bajo `aspec/changes/bootstrap-aspec-baseline/specs/` y promoverlas a `aspec/specs/` mediante `ancleto-sync-specs` tras aprobación del owner.
  **Descartado:** Escribir directamente en `aspec/specs/` saltando el flujo de propuesta.
  **Justificación:** Respeta el flujo `/cleto-propose` y permitió revisar límites y redacción antes de consolidar la fuente de verdad en `aspec/specs/`. Aprobada por el owner en el ítem 133.
  **Refs:** `package.json`, `angular.json`
  **Estado:** aprobado

- **memory_key:** aspec-scaffolding-deferral
  **Elección:** Enmendada tras aprobación del owner en el ítem 133: incluir el scaffolding raíz completo de Ancleto (`AGENTS.md`, `PRODUCT.md`, `.ancletorc` y el technical seed en `docs/technical-discovery/`) dentro de la ejecución `ancleto-apply` de este cambio, excluyendo los archivos del espejo estático de GitHub Pages en `docs/` mediante `discovery.exclude` y sin modificar el script `deploy` de `package.json`.
  **Descartado:** Diferir el scaffolding raíz a un cambio separado o alterar `package.json` dentro de este cambio baseline.
  **Justificación:** El owner aprobó explícitamente el scaffolding completo junto con la promoción de las 6 specs baseline; mantener intacto `package.json` evita tocar scripts de build/deploy mientras se documenta el riesgo de colisión entre `npm run deploy` (`rm -rf docs`) y `docs/technical-discovery/`.
  **Refs:** `package.json`, `.github/workflows/deploy.yml`, `docs/index.html`
  **Estado:** enmendado
