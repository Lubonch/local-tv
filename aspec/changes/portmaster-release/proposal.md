# Proposal: Versión PortMaster de Local TV con soporte de doble pantalla y listas M3U

> **Nota de contexto técnico (brownfield sin seed):** El repositorio no cuenta actualmente con `AGENTS.md`, `.ancleto/machine-env.md`, seed técnico de `aspec` ni especificaciones previas en `aspec/specs/`. Esta propuesta se fundamenta directamente en el estado actual del proyecto Angular 20 (`package.json`, `README.md`, `src/app/`, `.github/workflows/deploy.yml`) y establece las primeras especificaciones delta del cambio.

## Problem

Local TV existe hoy únicamente como una SPA web en Angular 20 (`src/app/`) publicada en GitHub Pages (`.github/workflows/deploy.yml`), dependiente de la File System Access API de navegadores Chromium y orientada a una sola playlist combinada de hasta dos carpetas seleccionadas manualmente por sesión.

Este modelo no puede ejecutarse de forma nativa ni ergonómica en consolas portátiles Linux ARM64 con **PortMaster** (incluyendo dispositivos de doble pantalla como **Anbernic RG DS / RG DS Plus** bajo **ROCKNIX** o **Bana Linux / BananaOS**):

- Las CFWs de PortMaster no garantizan un runtime Chromium ni WebView acelerado y operan con memoria y CPU acotadas.
- Los usuarios de consolas portátiles organizan su contenido directamente en carpetas dentro de la tarjeta SD y esperan **zapping inmediato con gamepad** entre canales (una subcarpeta = un canal), sin selectores de archivos por sesión.
- Los dispositivos de doble pantalla como RG DS permiten dedicar la pantalla inferior a la **grilla de canales** mientras la pantalla superior reproduce el video, un caso de uso imposible de resolver con la SPA web actual.
- La app web actual solo reproduce archivos locales (sin soporte de listas de streaming `.m3u` / `.m3u8`), no muestra logos propios por canal (`logo.png`) y asume disponibilidad de Geolocation API / navegador para el clima.
- Actualmente no existe empaquetado ni publicación automatizada en GitHub Releases para instalar Local TV desde PortMaster.

## Proposed change

Incorporar una **edición nativa de Local TV para PortMaster (`aarch64`)** dentro de un directorio aislado (`portmaster/`) en este mismo repositorio, preservando **sin cambios de comportamiento** la versión web actual y su despliegue a GitHub Pages.

La edición PortMaster incluirá:

1. **Descubrimiento unificado de canales (carpetas + M3U):**
   - Directorio raíz de canales dentro del port (`localtv/channels/` por defecto, configurable en `config.ini` o variable de entorno para apuntar a rutas de SD como `/roms/videos/channels` o `/storage/videos/channels`).
   - Cada subcarpeta directa dentro de la raíz representa un **canal local** distinto (nombre de carpeta = nombre de canal), cuyos videos internos (escaneo recursivo) se reproducen en bucle continuo estilo TV.
   - Soporte de archivos `.m3u` y `.m3u8` (Extended M3U y listas simples de URLs) para canales de streaming integrados en la misma numeración (`CANAL 01`, `CANAL 02`…) y flujo de zapping que las carpetas locales.

2. **Reproducción nativa y zapping adaptado a consolas portátiles:**
   - Aplicación nativa en **C++17 + SDL2 + OpenGL ES + `libmpv` (render API)** capaz de decodificar formatos locales amplios (MP4/H.264, MKV, H.265/HEVC, WebM, AVI, MOV, TS) y streams HLS/HTTP provenientes de listas M3U.
   - Control pensado primero para gamepad (`SDL_GameController` vía `$sdl_controllerconfig` de PortMaster, con soporte de teclado y táctil): zapping instantáneo `CH+`/`CH-`, cambio de video dentro del canal local, volumen, pausa y salida limpia estándar de PortMaster (`SELECT + START`).

3. **Soporte de doble pantalla (RG DS con ROCKNIX / Bana Linux) y fallback de pantalla única:**
   - Detección automática de topología de pantalla y backend desacoplado (`DisplayBackend`) para mostrar la **grilla de canales permanentemente en la pantalla inferior** (navegable con gamepad y táctil) mientras el video y el HUD se muestran en la pantalla superior.
   - Configuración explícita en `config.ini` (`display_mode=auto|dual|stacked|single` y `swap_screens=false|true`) para absorber diferencias entre compositores Wayland/Sway (ROCKNIX) y salidas apiladas o DRM/KMS (Bana Linux / BananaOS).
   - Fallback limpio a una **grilla OSD superpuesta** (activable/ocultable con botón) en consolas PortMaster de pantalla única o ante fallos al inicializar la segunda pantalla.

4. **Identidad visual de canal (logo local, hora y temperatura) con degradación offline:**
   - Soporte **exclusivamente local** de logos: `logo.png` opcional dentro de cada subcarpeta de canal y resolución local de logo para canales M3U (ruta local en `tvg-logo` o coincidencia local en `channels/logos/<canal>.png`, **sin descargas HTTP remotas**), renderizado en el HUD junto con la hora del sistema (`HH:MM`) y la temperatura (`XX°` / `--°`), respetando la estética TV minimalista de Local TV (`ON AIR`, banner transitorio `AHORA`, sin tarjetas opacas ni blur sobre el video).
   - Resolución de clima sin API keys replicando la cadena de la web (`config.ini` ciudad/coordenadas manuales → IP `get.geojs.io` / `ipwho.is` → `api.open-meteo.com` / `wttr.in`) en hilo en segundo plano con refresco horario y degradación limpia a `HH:MM  --°` cuando no hay red ni geolocalización.

5. **Empaquetado PortMaster y publicación automática en GitHub Releases:**
   - Estructura estándar de PortMaster (`Local TV.sh`, `localtv/`, `port.json` con `min_glibc: "2.31"`, `gameinfo.xml`, `screenshot.png`, `libs.aarch64/`, `licenses/`, `config.ini`, guía de `localtv/channels/`).
   - Workflow de GitHub Actions independiente (`.github/workflows/release-portmaster.yml`) que compila para `aarch64` sobre **Debian Bullseye (`glibc 2.31`)**, empaqueta el `.zip` instalable y su checksum `.sha256` y los publica en GitHub Releases sin afectar `.github/workflows/deploy.yml`.

## Scope

### In scope

- Arquitectura y código fuente de la aplicación nativa PortMaster (`aarch64`) en `portmaster/`.
- Escaneo de directorio raíz de canales basado en subcarpetas (1 subcarpeta = 1 canal) con reproducción continua aleatoria por canal y soporte de `logo.png` opcional.
- Parser de listas `.m3u` / `.m3u8` (Extended M3U y listas simples) y reproducción de streams en el mismo flujo de zapping y grilla.
- Motor de reproducción con `libmpv` + SDL2/GLES, controles de gamepad/teclado/táctil y estados TV (`SINTONIZANDO…`, `SIN SEÑAL`, banner `AHORA`).
- Soporte de doble pantalla para Anbernic RG DS / RG DS Plus (ROCKNIX y Bana Linux / BananaOS) con grilla de canales en la pantalla inferior y fallback OSD en pantalla única.
- HUD de canal (logo + reloj local + temperatura con manejo offline/sin geolocalización y configuración opcional en `config.ini`).
- Empaquetado estándar de PortMaster (`Local TV.sh`, `port.json`, `gameinfo.xml`, `screenshot.png`, librerías y licencias) y workflow automatizado de GitHub Releases.
- Pruebas unitarias automatizadas (descubrimiento de canales, parser M3U, lógica de zapping, cliente de clima/caché, selección de layout de pantallas) y verificación de empaquetado en CI.
- Documentación de instalación y estructura de carpetas/M3U para usuarios de PortMaster.

### Out of scope

- Modificaciones funcionales o visuales a la versión web Angular existente (`src/`, `docs/`, `.github/workflows/deploy.yml`).
- Soporte de arquitecturas distintas de `aarch64` (ej. `armhf` 32-bit o `x86_64` como paquete de release PortMaster, aunque pueda compilarse en `x86_64` localmente para desarrollo y pruebas).
- Envío oficial del port al repositorio central de PortMaster (`PortMaster-New` / `PortMaster-Releases`), más allá de cumplir sus convenciones de empaquetado para distribución directa vía GitHub Releases.
- Reproducción de subtítulos (`.srt` o pistas embebidas), grabación/DVR, guía EPG XMLTV avanzada o cuentas/autenticación Xtream Codes.
- Teclado virtual complejo dentro de la consola para escribir URLs o ciudades (la configuración manual de ciudad/coordenadas y rutas se resuelve vía `config.ini`, editable en SD o por SSH).

## Risks

- **Diferencias de pila gráfica de doble pantalla entre ROCKNIX y Bana Linux (BananaOS) en RG DS**: ROCKNIX puede exponer dos outputs vía Wayland/Sway (`SDL_GetNumVideoDisplays() == 2`) o un canvas vertical unificado, mientras que Bana Linux puede usar DRM/KMS directo o un esquema propio de ventanas/rotación; **mitigación**: abstraer el renderizado detrás de `DisplayBackend` con modos `auto`, `dual`, `stacked` y `single`, opción `swap_screens` y scripts de lanzamiento con overrides por `$CFW_NAME`, además de validar en hardware real antes del primer release estable.
- **Incompatibilidad de `glibc` o librerías compartidas entre CFWs de PortMaster**: un binario compilado en una distro muy reciente puede fallar al cargar en CFWs con `glibc` anterior o sin `libmpv`/FFmpeg instalados; **mitigación**: compilar en contenedor ARM64 sobre **Debian Bullseye (`glibc 2.31`)**, declarar `min_glibc: "2.31"` en `port.json` y empaquetar las dependencias no garantizadas en `libs.aarch64/` cargadas vía `LD_LIBRARY_PATH` con sus licencias en `licenses/`.
- **Tamaño del paquete y licenciamiento de FFmpeg / `libmpv`**: empaquetar FFmpeg completo incrementa el tamaño del `.zip` y exige cumplir licencias LGPL/GPL; **mitigación**: compilar o empaquetar una build acotada (solo demuxers/decoders/protocolos necesarios para video local y HLS/HTTP) bajo configuración LGPL cuando sea viable y adjuntar todos los archivos `LICENSE.*` en `localtv/licenses/`.
- **Streams M3U lentos, caídos o sin Wi-Fi en consola portátil**: una llamada de red bloqueante puede congelar la UI o impedir cambiar de canal; **mitigación**: ejecutar la carga de streams de forma asíncrona en `libmpv` con timeouts acotados (`network-timeout`), estado `SINTONIZANDO…` / `SIN SEÑAL` no bloqueante y cancelación inmediata al hacer zap hacia otro canal.
- **Deriva (drift) de sticks analógicos en menú/grilla (reportado en BananaOS / handhelds)**: lecturas mínimas del stick pueden provocar desplazamiento continuo en la grilla; **mitigación**: aplicar zona muerta (deadzone >= 40%) y repetición controlada (key repeat con retardo inicial) para ejes analógicos, priorizando D-pad y entrada táctil.
- **Desacople visual o de convenciones respecto a Local TV web**: la versión nativa podría sentirse como una app distinta; **mitigación**: reutilizar los tokens visuales documentados en `src/styles.css` (`#000000`, `#e11d2e`, `#2f6fed`, sombra OSD sin tarjetas opacas, etiquetas `CANAL XX`, `ON AIR`, `AHORA`, `SINTONIZANDO…`, `SIN SEÑAL`).

## Decisiones

- **memory_key:** portmaster-native-runtime
  **Elección:** Construir la versión PortMaster como aplicación nativa en C++17 + CMake utilizando SDL2 (video, gamepad, táctil), OpenGL ES 2/3, `libmpv` (render API) para reproducción local/M3U, FreeType (`freetype2`) para tipografía OSD UTF-8, `libpng` para carga de `logo.png` y `libcurl` exclusivamente para consultas HTTP de clima.
  **Descartado:** Reutilizar la SPA Angular dentro de Electron/Chromium/WebView (inviable en CFWs PortMaster por ausencia de runtime, alto consumo de RAM y falta de control multi-pantalla); Python + pygame + python-mpv (overhead de empaquetar intérprete y dependencias binarias en ARM64); Godot/LÖVE (soporte limitado para `libmpv` nativo con HLS/M3U y ventanas multi-display en Wayland/DRM); Rust (viable, pero mayor fricción de FFI `unsafe` con `libmpv`/SDL2/DRM y menor alineación con toolchains estándar de PortMaster); `SDL2_ttf` (agrega dependencia extra respecto a usar `freetype2` directamente, ya disponible en Linux/Bullseye).
  **Justificación:** C++17 + SDL2 + `libmpv` ofrece huella mínima de RAM (~30–60 MB), decodificación universal de video local y streams HLS/M3U con soporte de aceleración por hardware (`hwdec=auto-safe`), integración directa con `$sdl_controllerconfig` de PortMaster y control explícito sobre múltiples ventanas/viewports en Wayland/X11/KMSDRM.
  **Refs:** `package.json`, `README.md`, `aspec/changes/portmaster-release/specs/portmaster-playback-and-zapping/spec.md`
  **Estado:** aprobado

- **memory_key:** monorepo-web-isolation
  **Elección:** Mantener la versión PortMaster en un subdirectorio dedicado `portmaster/` dentro del repositorio actual, con su propio sistema de build (CMake) y su propio workflow de GitHub Actions (`.github/workflows/release-portmaster.yml`), sin modificar `src/`, `docs/`, `package.json` ni `.github/workflows/deploy.yml`.
  **Descartado:** Crear un repositorio separado (fragmenta releases, identidad del proyecto y documentación); adaptar la app Angular para compilar un target híbrido (acopla dependencias web innecesarias y arriesga regresiones en GitHub Pages).
  **Justificación:** Garantiza cero impacto sobre la versión web actual y permite publicar releases unificados del proyecto Local TV desde el mismo repositorio.
  **Refs:** `package.json`, `.github/workflows/deploy.yml`, `aspec/changes/portmaster-release/specs/portmaster-github-release/spec.md`
  **Estado:** aprobado

- **memory_key:** dual-screen-display-abstraction
  **Elección:** Introducir una abstracción `DisplayBackend` con tres estrategias ordenadas (`SDL2MultiWindowBackend` cuando hay >= 2 displays SDL2, `SDL2SplitCanvasBackend` cuando el compositor expone ambas pantallas como un único lienzo vertical apilado, y `SingleScreenOSDBackend` como fallback con grilla superpuesta), complementada por configuración explícita (`display_mode=auto|dual|stacked|single`, `swap_screens=false|true`) y detección por entorno CFW (`$CFW_NAME`) en `Local TV.sh`.
  **Descartado:** Asumir siempre `SDL_GetNumVideoDisplays() == 2` con índices fijos 0/1 (falla cuando ROCKNIX/Sway o Bana Linux invierten `DSI-1`/`DSI-2` o exponen un canvas unificado); acoplar la lógica directamente a `libdrm` como único backend (rompe compatibilidad con compositores Wayland y complica pruebas en escritorio).
  **Justificación:** Maximiza la compatibilidad real entre ROCKNIX y Bana Linux (BananaOS) en RG DS / RG DS Plus, permite invertir pantallas sin recompilar y asegura degradación segura en cualquier consola PortMaster de una sola pantalla.
  **Refs:** `aspec/changes/portmaster-release/specs/dual-screen-channel-grid/spec.md`
  **Estado:** aprobado

- **memory_key:** unified-channel-model-folders-and-m3u
  **Elección:** Usar `localtv/channels/` dentro del port como directorio raíz por defecto (con override vía `config.ini` o `LOCALTV_CHANNELS_DIR`) y unificar canales locales basados en subcarpetas (cada subcarpeta inmediata es un canal con playlist continua aleatoria y `logo.png` opcional) y entradas de listas `.m3u` / `.m3u8` (ubicadas en `channels/` o `playlists/`) dentro de una única lista ordenada de `Channel` con numeración consecutiva (`CANAL 01`, `CANAL 02`…) y zapping unificado.
  **Descartado:** Exigir una ruta externa fija en `/roms/...` por defecto (varía según CFW); separar archivos locales y streams M3U en dos modos o aplicaciones distintas (rompe la experiencia de TV continua); usar la semántica actual de la web donde cada video individual es un "canal" en la grilla.
  **Justificación:** Mantiene el port autocontenido al descomprimir en PortMaster y permite organizar carpetas temáticas junto a canales en vivo de `.m3u` con zapping fluido desde la misma grilla.
  **Refs:** `src/app/services/playlist.service.ts`, `src/app/components/channel-grid/channel-grid.html`, `aspec/changes/portmaster-release/specs/channel-discovery-and-m3u/spec.md`
  **Estado:** aprobado

- **memory_key:** local-only-channel-logos
  **Elección:** Resolver logos de canal exclusivamente desde el sistema de archivos local (`logo.png` dentro de cada subcarpeta de canal, ruta local declarada en `tvg-logo` o archivo local coincidente en `channels/logos/<canal>.png`), sin realizar descargas HTTP/HTTPS remotas para `tvg-logo` y cayendo limpiamente al watermark/badge `LOCAL TV` cuando no exista un archivo PNG local válido.
  **Descartado:** Descargar y cachear imágenes remotas desde URLs `http://` o `https://` presentes en atributos `tvg-logo` de listas M3U (genera latencia, consumo de disco, fallos TLS/offline y superficie innecesaria de red).
  **Justificación:** Mantiene el arranque y el zapping rápidos y predecibles en consolas portátiles frecuentemente offline, reduciendo complejidad y fallos en listas IPTV externas.
  **Refs:** `aspec/changes/portmaster-release/specs/channel-discovery-and-m3u/spec.md`, `aspec/changes/portmaster-release/specs/channel-branding-and-hud/spec.md`
  **Estado:** aprobado

- **memory_key:** offline-first-weather-and-hud
  **Elección:** Mantener el reloj local siempre activo desde el reloj del sistema y resolver la temperatura en un hilo asíncrono de fondo sin API keys con prioridad: (1) ciudad o coordenadas configuradas en `config.ini`, (2) ubicación aproximada por IP (`get.geojs.io` → `ipwho.is`), (3) clima vía `api.open-meteo.com` → `wttr.in`, con actualización horaria, caché en disco de última lectura/ciudad y degradación silenciosa a `HH:MM  --°` sin bloquear el video cuando la consola está offline.
  **Descartado:** Exigir conexión a internet o API keys de terceros; mostrar diálogos modales de error de clima sobre el video (arruina la experiencia pasiva en handhelds frecuentemente offline).
  **Justificación:** Reutiliza exactamente la filosofía y proveedores gratuitos validados en `src/app/services/weather.service.ts` adaptados a un entorno Linux portátil sin Geolocation API del navegador.
  **Refs:** `src/app/services/weather.service.ts`, `src/app/components/overlay/overlay.html`, `src/styles.css`, `aspec/changes/portmaster-release/specs/channel-branding-and-hud/spec.md`
  **Estado:** aprobado

- **memory_key:** portmaster-arm64-release-pipeline
  **Elección:** Compilar y empaquetar el binario `aarch64` en GitHub Actions (`.github/workflows/release-portmaster.yml`) dentro de un contenedor ARM64 basado en **Debian Bullseye (`glibc 2.31`)**, declarando `"min_glibc": "2.31"` en `port.json` y empaquetando `libs.aarch64/`, `licenses/`, `Local TV.sh`, `port.json`, `gameinfo.xml`, `screenshot.png` y `config.ini` en un `.zip` + `.sha256` publicado automáticamente en GitHub Releases ante tags `v*` o `workflow_dispatch`.
  **Descartado:** Compilar sobre Ubuntu 22.04 (`glibc 2.35`) o `ubuntu-latest` (menor compatibilidad hacia atrás con CFWs antiguos); exigir a los usuarios compilar en el dispositivo (inviable en consolas portátiles).
  **Justificación:** Debian Bullseye (`glibc 2.31`) maximiza la compatibilidad binaria entre CFWs de PortMaster (ROCKNIX, Bana Linux, ArkOS, MuOS, KNULLI, AmberELEC) entregando un artefacto instalable de un solo paso sin afectar el deploy web.
  **Refs:** `.github/workflows/deploy.yml`, `aspec/changes/portmaster-release/specs/portmaster-github-release/spec.md`
  **Estado:** aprobado
