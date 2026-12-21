# Local TV — Edición PortMaster (ARM64)

Aplicación nativa de **Local TV** en **C++17 + SDL2 + OpenGL ES + `libmpv`** diseñada para consolas portátiles Linux ARM64 con **PortMaster**, con soporte de **doble pantalla** para **Anbernic RG DS / RG DS Plus** (ROCKNIX y Bana Linux / BananaOS) y fallback automático a grilla OSD en dispositivos de pantalla única.

> La versión web en Angular (`src/`, `docs/`, `.github/workflows/deploy.yml`) permanece completamente intacta e independiente.

## Características

- **Canales por carpeta:** cada subcarpeta dentro de `localtv/channels/` es un canal independiente (nombre de carpeta = nombre del canal) con reproducción aleatoria continua de todos sus videos internos.
- **Listas de streaming M3U / M3U8:** colocá archivos `.m3u` o `.m3u8` en `localtv/channels/` o `localtv/channels/playlists/` para integrarlos en la misma numeración (`CANAL 01`, `CANAL 02`…) y flujo de zapping.
- **Logos locales por canal:** colocá un archivo `logo.png` dentro de cada subcarpeta de canal (o en `channels/logos/<canal>.png` / ruta local en `tvg-logo` para canales M3U). No realiza descargas HTTP remotas de imágenes `tvg-logo`.
- **Reloj + temperatura offline-first:** reloj local del sistema (`HH:MM`) siempre disponible y consulta de clima sin API keys en hilo en segundo plano (`config.ini` → IP `get.geojs.io` / `ipwho.is` → `api.open-meteo.com` / `wttr.in`) con degradación limpia a `HH:MM  --°` sin conexión.
- **Doble pantalla (RG DS):** muestra el video y HUD en la pantalla superior y la **grilla de canales** permanente e interactiva (gamepad + táctil) en la pantalla inferior. En consolas de una sola pantalla muestra una grilla OSD activable con botón.

## Instalación en PortMaster

1. Descargá `local-tv-portmaster-<versión>-aarch64.zip` desde **GitHub Releases**.
2. Extraé el contenido dentro de tu directorio `ports/` (por ejemplo `/roms/ports/` o `/storage/roms/ports/`), de modo que queden:
   - `ports/Local TV.sh`
   - `ports/localtv/`
3. Agregá tus carpetas de canales y/o archivos `.m3u`/`.m3u8` en `ports/localtv/channels/`:

```text
ports/localtv/channels/
├── 01 - Dibujos/
│   ├── logo.png           # Opcional (PNG local)
│   ├── episodio_01.mp4
│   └── episodio_02.mkv
├── 02 - Peliculas/
│   ├── logo.png           # Opcional (PNG local)
│   └── pelicula.mp4
├── logos/                 # Opcional: logos PNG locales para canales M3U
│   └── Noticias 24.png
└── tv_online.m3u8         # Opcional: canales de streaming
```

4. Lanzá **Local TV** desde el menú de Ports.

## Configuración (`ports/localtv/config.ini`)

| Clave | Default | Descripción |
|-------|---------|-------------|
| `channels_dir` | `channels` | Ruta raíz de canales (relativa a `localtv/` o absoluta en SD, ej. `/roms/videos/channels`). También acepta `LOCALTV_CHANNELS_DIR`. |
| `display_mode` | `auto` | `auto`, `dual` (2 ventanas SDL2), `stacked` (lienzo vertical partido) o `single` (grilla OSD). |
| `swap_screens` | `false` | Invertir pantalla superior e inferior si tu CFW expone `DSI-1` / `DSI-2` al revés. |
| `weather_city` | *(vacío)* | Ciudad manual opcional para el clima (sin API key). |
| `weather_lat` / `weather_lon` | *(vacío)* | Coordenadas exactas opcionales (evita geocodificación e IP). |
| `stick_deadzone` | `0.45` | Zona muerta del stick analógico (`0.40`–`0.90`) para evitar deriva en handhelds. |

## Controles

| Gamepad | Teclado | Acción |
|---------|---------|--------|
| `L1` / `R1` | `PgUp` / `PgDn` | Zapping de canal (`CH-` / `CH+`) |
| `D-Pad ↑` / `↓` (o stick) | `↑` / `↓` | Navegar grilla de canales |
| `A` (o toque en pantalla inferior) | `Enter` | Sintonizar canal |
| `Y` / `SELECT` | `G` | Abrir / cerrar grilla OSD (pantalla única) |
| `B` | `Esc` | Cerrar grilla OSD |
| `L2` / `R2` o `D-Pad ←`/`→` | `←` / `→` | Video anterior / siguiente dentro del canal local |
| `X` / `START` | `Espacio` | Pausar / reanudar |
| — | `+` / `-` / `M` | Subir / bajar volumen / silenciar |
| `SELECT + START` | `Esc` / `Q` | Salir a PortMaster |

## Compilación y empaquetado

### Build local (desarrollo y pruebas unitarias)

```bash
cmake -S portmaster -B /tmp/localtv-build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/localtv-build -j"$(nproc)"
ctest --test-dir /tmp/localtv-build --output-on-failure
```

### Build y paquete oficial ARM64 sobre Debian Bullseye (`glibc 2.31`)

```bash
./portmaster/scripts/build-bullseye-arm64.sh 1.0.0 ./portmaster/dist
```

El workflow `.github/workflows/release-portmaster.yml` ejecuta este mismo proceso automáticamente al publicar un tag `v*` o mediante `workflow_dispatch`.
