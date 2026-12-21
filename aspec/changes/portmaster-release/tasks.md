# Tasks: Versión PortMaster de Local TV con soporte de doble pantalla y listas M3U

> Nota: Las tareas de implementación y las tareas de prueba/validación están separadas deliberadamente para permitir ejecución y verificación independientes.

## Phase 1: Estructura base PortMaster y configuración

- [x] Crear la estructura aislada `portmaster/` con `CMakeLists.txt` (C++17), integración de SDL2, OpenGL ES 2/3, `libmpv`, FreeType (`freetype2`), `libpng` y `libcurl` (solo para clima), y soporte de build tanto para desarrollo en host como ARM64 (`aarch64`) sobre Debian Bullseye (`glibc 2.31`).
- [x] Implementar la carga de `config.ini` y variables de entorno (`LOCALTV_CHANNELS_DIR`, `LOCALTV_DISPLAY_MODE`, `LOCALTV_SWAP_SCREENS`) con valores por defecto seguros (`localtv/channels/` dentro del port, `display_mode=auto`, `swap_screens=false`, `weather_city`, `weather_lat`, `weather_lon`).
- [x] Crear la plantilla inicial `portmaster/packaging/localtv/config.ini` y una guía breve en `portmaster/packaging/localtv/channels/README.txt` explicando cómo crear subcarpetas de canales, `logo.png` y listas `.m3u`/`.m3u8`.

## Phase 2: Descubrimiento de canales locales y parser M3U

- [x] Implementar el modelo de dominio unificado `Channel` (id, número de canal, nombre, tipo `local` | `stream`, ruta de logo local opcional `logo_path`, lista de videos locales o URL de stream, metadatos opcionales de grupo).
- [x] Implementar el escáner del directorio raíz de canales: detectar cada subcarpeta inmediata como un canal local, recolectar recursivamente los videos con extensiones soportadas (`.mp4`, `.mkv`, `.webm`, `.avi`, `.mov`, `.m4v`, `.flv`, `.ts`, `.ogv`, `.3gp`, `.wmv`), detectar `logo.png` opcional y omitir subcarpetas vacías sin interrumpir el escaneo.
- [x] Implementar el parser de listas `.m3u` y `.m3u8` (Extended M3U con `#EXTINF`, `tvg-name`, `tvg-logo` resuelto solo a rutas locales sin descargas HTTP, `group-title`, además de listas simples de URLs) para archivos colocados en el directorio raíz de canales o subcarpeta `playlists/`, tolerando líneas vacías, comentarios y entradas malformadas.
- [x] Implementar el ensamblador de grilla unificada que combina canales locales y canales M3U con ordenamiento determinista (orden natural/alfanumérico) y numeración correlativa (`CANAL 01`, `CANAL 02`…), devolviendo estado vacío claro (`SIN SEÑAL`) cuando no se encuentren canales reproducibles.

## Phase 3: Motor de reproducción (`libmpv`), zapping y controles

- [x] Implementar el wrapper de `libmpv` usando la Render API sobre OpenGL ES (`hwdec=auto-safe`, `network-timeout` acotado, manejo de eventos asíncronos de buffering, fin de archivo y error de reproducción).
- [x] Implementar el gestor de playlist aleatoria continua por canal local (ciclo Fisher-Yates sin repetición inmediata, avance automático al finalizar cada archivo y salto automático ante archivos corruptos o no decodificables).
- [x] Implementar el controlador de zapping (`CH+` / `CH-` cíclico, sintonización directa por índice, siguiente/anterior video dentro de un canal local, pausa/reanudación, volumen y silencio) con cancelación inmediata de cargas de streams en curso al cambiar de canal.
- [x] Implementar el mapeo de entrada portátil (`SDL_GameController` vía `$sdl_controllerconfig`, teclado de escritorio y eventos táctiles) con zona muerta en sticks analógicos (>= 40%), repetición controlada y combinación estándar de salida PortMaster (`SELECT + START` / `Esc`).

## Phase 4: Soporte de doble pantalla (RG DS) y grilla de canales

- [x] Implementar la abstracción `DisplayBackend` y el detector de topología en arranque con soporte para `SDL2MultiWindowBackend` (>= 2 pantallas SDL2), `SDL2SplitCanvasBackend` (lienzo vertical unificado) y `SingleScreenOSDBackend` (pantalla única), respetando `display_mode` y `swap_screens`.
- [x] Implementar el renderizador de la **grilla de canales** estilo Local TV (encabezado `GRILLA / CANALES`, filas con `CANAL XX`, miniatura de logo o badge, nombre del canal, indicador `EN VIVO` para M3U, etiqueta `ON AIR` con punto `#e11d2e` para el canal activo y pie de ayuda de controles).
- [x] Conectar la grilla persistente en la pantalla inferior cuando el backend activo es de doble pantalla (RG DS bajo ROCKNIX / Bana Linux), sincronizando en tiempo real foco, canal activo y título actual, con soporte de desplazamiento y selección tanto por gamepad como por toque táctil.
- [x] Conectar la grilla superpuesta (OSD) activable/ocultable en modo pantalla única, asegurando que el reproductor continúe o pause limpiamente y que los controles no interfieran al navegar o cerrar la grilla.

## Phase 5: Branding de canal (`logo.png`), reloj y clima offline-first

- [x] Implementar la carga y caché de texturas para logos locales (`logo.png` por canal local y resolución estrictamente local de `tvg-logo` / `channels/logos/<canal>.png` sin descargas HTTP), con preservación de relación de aspecto, límites de tamaño seguro y fallback al watermark `LOCAL TV` cuando falte o sea inválido.
- [x] Implementar el HUD de video alineado con `src/styles.css` (reloj local `HH:MM`, temperatura `XX°` o `--°`, logo de canal, estados `SINTONIZANDO…` y `SIN SEÑAL`, y banner transitorio `AHORA` al cambiar de canal o video que se oculta automáticamente).
- [x] Implementar el servicio de clima en hilo de fondo sin bloqueo: prioridad a ciudad/coordenadas de `config.ini`, fallback a IP (`get.geojs.io` → `ipwho.is`), consulta de clima (`api.open-meteo.com` → `wttr.in`), actualización cada 60 minutos, persistencia de última lectura/ciudad en caché local y degradación silenciosa a `--°` sin conexión.

## Phase 6: Empaquetado PortMaster y workflow de GitHub Releases

- [x] Crear los archivos de paquete PortMaster en `portmaster/packaging/`: script de lanzamiento `Local TV.sh` (terminaciones `LF`, integración de `$controlfolder/control.txt`, `mod_${CFW_NAME}.txt`, `get_controls`, `LD_LIBRARY_PATH`, detección/overrides CFW para ROCKNIX y Bana Linux), `port.json`, `gameinfo.xml`, `screenshot.png` (640x480) y directorio `licenses/`.
- [x] Crear el script de empaquetado `portmaster/scripts/package.sh` que ensambla el binario `aarch64`, las librerías requeridas en `localtv/libs.aarch64/`, las licencias correspondientes y genera el archivo `.zip` instalable junto a su checksum `.sha256`.
- [x] Crear el workflow `.github/workflows/release-portmaster.yml` (disparado por tags `v*` y `workflow_dispatch`) que compila en contenedor ARM64 basado en Debian Bullseye (`glibc 2.31`), ejecuta el empaquetado y adjunta el `.zip` y `.sha256` a GitHub Releases sin modificar `.github/workflows/deploy.yml`.
- [x] Documentar en `portmaster/README.md` los requisitos, instalación en PortMaster, estructura de `localtv/channels/`, soporte de `logo.png` local, listas `.m3u`/`.m3u8` y configuración de doble pantalla para RG DS (ROCKNIX / Bana Linux), manteniendo intactos los archivos de la app web.

## Phase 7: Pruebas automatizadas y validación

- [x] Escribir pruebas unitarias para el escáner de carpetas de canales (subcarpetas válidas, escaneo recursivo, detección de `logo.png`, exclusión de carpetas vacías y manejo de rutas inexistentes).
- [x] Escribir pruebas unitarias para el parser `.m3u` / `.m3u8` (Extended M3U con atributos `tvg-name`/`tvg-logo`/`group-title`, listas simples de URLs, líneas corruptas y unificación de numeración con canales locales).
- [x] Escribir pruebas unitarias para la lógica de zapping y playlist aleatoria (wrap-around `CH+`/`CH-`, selección directa, no repetición inmediata dentro del ciclo, cancelación al cambiar de canal).
- [x] Escribir pruebas unitarias para el resolver de clima offline-first (ciudad manual en `config.ini`, fallback `geojs` → `ipwho`, fallback `open-meteo` → `wttr.in`, recuperación desde caché y degradación offline a `--°` mediante clientes HTTP simulados).
- [x] Escribir pruebas unitarias para la selección de `DisplayBackend` y asignación top/bottom (modos `auto`, `dual`, `stacked`, `single`, `swap_screens=true` y fallback ante fallo de segunda pantalla).
- [x] Empaquetado PortMaster sin symlinks (compatible con FAT32/exFAT) con compuerta de verificación ELF / `DT_NEEDED` en `package.sh` y `build-bullseye-arm64.sh`, y directorios de fallback condicional por subsistema (`libs.aarch64/fallback/<grupo>/`) para CFWs mínimas como BananaOS (sin Wayland/X11/GL/PulseAudio/systemd) sin pisar librerías nativas de ROCKNIX.
- [ ] Validar en CI la compilación `aarch64`, la ejecución de la suite unitaria y la integridad del `.zip` PortMaster (presencia de `Local TV.sh` en LF, `port.json` válido, `screenshot.png` 640x480, `libs.aarch64/` sin symlinks ni ELFs truncados y cierre `DT_NEEDED` completo, `licenses/` y ausencia de regresiones en `npm run build:prod` y `npx ng test --watch=false --browsers=ChromeHeadless`).
- [ ] Ejecutar verificación manual de humo en hardware objetivo (validado en vivo en **Anbernic RG DS con BananaOS 0.8.1**: doble pantalla `KMSDRM` 640x480 `DSI-2`/`DSI-1`, Panfrost GLES2, video `libmpv`, audio ALSA `banana_eq`, gamepad `retrogame_joypad`, doble panel táctil Goodix, clima HTTPS en caché y salida limpia; pendiente ROCKNIX y al menos un dispositivo PortMaster de pantalla única).
