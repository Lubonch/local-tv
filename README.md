# Local TV

**Tu canal personal de videos.** Reproduce de forma continua y aleatoria los videos de tus
carpetas, con un overlay de hora y temperatura con estética de canal de televisión.

[![Demo en vivo](https://img.shields.io/badge/Demo-GitHub%20Pages-2f6fed?logo=githubpages&logoColor=white)](https://lubonch.github.io/local-tv/)
[![Angular](https://img.shields.io/badge/Angular-20-dd0031?logo=angular&logoColor=white)](https://angular.dev/)
[![Licencia](https://img.shields.io/badge/Licencia-MIT-4caf50)](LICENSE)

**Sitio en vivo:** https://lubonch.github.io/local-tv/

Última actualización: Diciembre 2026

---

## Tabla de contenidos

- [¿Qué es Local TV?](#qué-es-local-tv)
- [Capturas](#capturas)
- [Características](#características)
- [Requisitos](#requisitos)
- [Inicio rápido](#inicio-rápido)
- [Scripts disponibles](#scripts-disponibles)
- [Controles de teclado](#controles-de-teclado)
- [Formatos y subtítulos](#formatos-y-subtítulos)
- [Clima y geolocalización](#clima-y-geolocalización)
- [Despliegue](#despliegue)
- [Estructura del proyecto](#estructura-del-proyecto)
- [Navegadores compatibles](#navegadores-compatibles)
- [Preguntas frecuentes](#preguntas-frecuentes)
- [Solución de problemas](#solución-de-problemas)
- [Tecnología](#tecnología)
- [Licencia y autor](#licencia-y-autor)

---

## ¿Qué es Local TV?

Local TV es una aplicación web (SPA) construida con Angular 20 que convierte una carpeta de
videos local en un "canal" que se reproduce sin interrupciones. Usa la
[File System Access API](https://developer.mozilla.org/es/docs/Web/API/File_System_Access_API)
para leer los archivos directamente desde el navegador: **ningún video se sube a un servidor**,
todo el procesamiento ocurre en tu equipo.

Está pensada para dejar de fondo mientras trabajás, estudiás o descansás.

---

## Capturas

![Pantalla inicial del selector de carpeta](screenshots/selector-desktop.png)

*Pantalla inicial en escritorio.*

| Mobile | Overlay sobre fondo claro |
|--------|---------------------------|
| ![Vista mobile](screenshots/selector-mobile.png) | ![Overlay de hora y temperatura](screenshots/overlay-preview-white.png) |

---

## Características

- **Reproducción aleatoria continua:** mezcla los videos y pasa al siguiente automáticamente.
- **Hasta dos carpetas:** combiná dos directorios en una sola playlist.
- **Estética de canal (OSD):** bug de hora y clima, watermark `LOCAL TV`, controles y barra de
  progreso que se ocultan solos (sin tarjetas ni blur sobre el video).
- **Banner de cambio de canal:** al entrar un video nuevo aparece `AHORA` + nombre durante
  unos segundos y cede si abrís los controles.
- **Pantalla de sintonía:** estados `SIN SEÑAL`, `SINTONIZANDO…` y `EN SINTONÍA` al elegir
  carpetas.
- **Recuerda tus carpetas:** guarda los permisos en IndexedDB para no volver a seleccionarlas.
- **Atajos de teclado:** control total sin mouse.
- **Barra de progreso y volumen:** navegación y audio a mano.
- **Subtítulos:** pistas embebidas (MP4/WebM) y archivos `.srt` junto al video.
- **Pantalla completa:** modo inmersivo para ver como un canal real.
- **Interfaz oscura y minimalista:** orientada a no distraer del contenido.

---

## Requisitos

- **Node.js 20 o superior** y npm.
- **Navegador basado en Chromium:** Chrome, Edge o Brave, con soporte para File System Access API.
- **Contexto seguro:** la app debe servirse por HTTPS o en `localhost` (`http://localhost:4200`),
  requisito de la File System Access API y de la geolocalización.
- Conexión a internet solo para el clima; la reproducción de video es local y funciona offline.

---

## Inicio rápido

```bash
git clone https://github.com/Lubonch/local-tv.git
cd local-tv
npm install
npm start
```

Luego:

1. Abrí http://localhost:4200 en Chrome o Edge.
2. Permití la geolocalización (para la temperatura).
3. Seleccioná tu carpeta de videos (y opcionalmente una segunda).
4. ¡Listo! El canal empieza a reproducir.

---

## Scripts disponibles

| Comando | Descripción |
|---------|-------------|
| `npm start` | Servidor de desarrollo en `http://localhost:4200`. |
| `npm run build` | Build de producción (salida en `dist/local-tv/browser`). |
| `npm run build:prod` | Build de producción con `base-href /local-tv/` (usado por el deploy). |
| `npm run deploy` | Build de producción y copia el resultado a `docs/`. |
| `npm run serve:prod` | Sirve el build de `dist/local-tv/browser` en `http://localhost:8080`. |
| `npm run watch` | Build en modo desarrollo con recarga. |
| `npm test` | Tests unitarios con Karma + Jasmine (ChromeHeadless). |

---

## Controles de teclado

| Tecla | Acción |
|-------|--------|
| `Espacio` | Pausar/Reproducir |
| `→` | +5 segundos |
| `←` | -5 segundos |
| `Shift + →` | Siguiente video |
| `Shift + ←` | Video anterior |
| `J` | -10 segundos |
| `L` | +10 segundos |
| `0-9` | Saltar al 0%-90% |
| `↑` | Subir volumen |
| `↓` | Bajar volumen |
| `M` | Silenciar/Activar audio |
| `C` | Activar/Desactivar subtítulos |
| `F` | Pantalla completa |
| `Esc` | Salir de pantalla completa |

---

## Formatos y subtítulos

Se reproducen los formatos que soporte el navegador: MP4, MKV, WebM, AVI, MOV, M4V, etc.
**Recomendado:** MP4 con H.264 para la mejor compatibilidad.

Los subtítulos se detectan automáticamente desde:

- Pistas embebidas en el video (MP4, WebM).
- Archivos `.srt` con el mismo nombre que el video, en la misma carpeta.

**Nota sobre MKV:** los navegadores no pueden leer subtítulos embebidos en MKV. Extraé los
subtítulos a `.srt` o convertí el archivo conservando el video:

```bash
ffmpeg -i video.mkv -map 0:s:0 subtitles.srt
ffmpeg -i video.mkv -c copy video.mp4
```

### H.265 / HEVC

Si escuchás audio pero no ves imagen, el archivo probablemente esté codificado en H.265, que la
mayoría de navegadores no soporta. Convertí a H.264:

```bash
ffmpeg -i video_h265.mp4 -c:v libx264 -c:a copy video_h264.mp4
```

La app detecta algunos casos problemáticos y muestra un mensaje de error específico.

### Symlinks

Por restricciones de seguridad de la File System Access API, los symlinks que apuntan **fuera**
de la carpeta seleccionada no son accesibles. Copiá los archivos, seleccioná la carpeta raíz que
los contenga o usá enlaces duros (`ln archivo.mp4 enlace.mp4`).

---

## Clima y geolocalización

La app usa tu ubicación para mostrar la temperatura y la actualiza **cada hora** para no
sobrecargar las APIs gratuitas. Hay dos fuentes de respaldo, ambas sin API keys:

1. [Open-Meteo](https://open-meteo.com/) (primaria).
2. [wttr.in](https://wttr.in/) (respaldo).

Si ambas fallan, el overlay muestra `HH:MM  --°`. Si no ves temperatura, verificá que hayas
permitido la geolocalización.

---

## Despliegue

El despliegue es **automático** mediante GitHub Actions a GitHub Pages
(`.github/workflows/deploy.yml`): al hacer push a `main`, el workflow instala dependencias con
`npm ci`, ejecuta `npm run build:prod` y publica `dist/local-tv/browser` en Pages.

**Sitio publicado:** https://lubonch.github.io/local-tv/

El repositorio conserva además un build estático en `docs/` como espejo. Para regenerarlo
manualmente:

```bash
npm run deploy
```

---

## Estructura del proyecto

```
src/
├── app/
│   ├── components/
│   │   ├── overlay/               # Rótulo de hora y clima sobre el video
│   │   ├── folder-selector/       # Selección y escaneo de carpetas
│   │   ├── video-player/          # Reproductor y controles
│   │   ├── video-info-overlay/    # Nombre del video actual
│   │   ├── video-progress-bar/    # Barra de progreso y seek
│   │   ├── volume-control/        # Control de volumen
│   │   ├── subtitle-control/      # Selección de subtítulos
│   │   ├── weather-icon/          # Íconos SVG del clima
│   │   └── random-mode-indicator/ # Indicador de modo aleatorio
│   ├── services/
│   │   ├── clock.service.ts       # Reloj en tiempo real
│   │   ├── weather.service.ts     # Clima (Open-Meteo + wttr.in)
│   │   ├── file-system.service.ts # File System Access API
│   │   ├── playlist.service.ts    # Playlist y reproducción aleatoria
│   │   ├── storage.service.ts     # Persistencia en IndexedDB
│   │   └── logger.service.ts      # Logs condicionados por entorno
│   ├── app.ts / app.html          # Shell de la aplicación
│   └── app.config.ts              # Configuración (router, HTTP, zoneless)
├── environments/                  # Configuración por entorno
├── styles.css                     # Tokens y estilos globales
└── index.html                     # HTML raíz
docs/                              # Build estático (espejo de GitHub Pages)
screenshots/                       # Capturas para la documentación
```

---

## Navegadores compatibles

- Chrome (recomendado)
- Edge
- Brave
- Firefox: soporte limitado (sin File System Access API completa)

---

## Preguntas frecuentes

**¿Necesito API keys?**
No. El clima usa Open-Meteo y wttr.in, ambas gratuitas y sin registro.

**¿Funciona sin internet?**
Sí, salvo la temperatura. La reproducción de videos es totalmente local.

**¿Se suben mis videos a algún servidor?**
No. Todo se lee y reproduce localmente en tu navegador.

**¿Guarda mi carpeta?**
Sí, usando IndexedDB. No funciona en modo incógnito.

**¿Cuántos videos soporta?**
Miles: escanea recursivamente todas las subcarpetas seleccionadas.

**¿Puedo usarla en el celular?**
La interfaz es responsive, pero la File System Access API requiere un navegador basado en
Chromium de escritorio (o Chromium para Android con soporte).

---

## Solución de problemas

**No aparece la temperatura**
Verificá que hayas permitido la geolocalización y que la app se sirva en contexto seguro
(HTTPS o `localhost`).

**El overlay muestra `--°`**
Ambas APIs de clima (Open-Meteo y wttr.in) fallaron o no hay permisos de ubicación. Se
reintenta automáticamente cada hora.

**No puedo seleccionar la carpeta**
Usá Chrome/Edge actualizado y asegurate de estar en `https://` o `http://localhost`. La File
System Access API no funciona en contextos inseguros ni en Firefox.

**Se escucha el audio pero no se ve la imagen**
El video puede estar en H.265/HEVC. Convertilo a H.264 (ver [H.265 / HEVC](#h265--hevc)).

**No aparecen los subtítulos de un MKV**
Los navegadores no leen subtítulos embebidos en MKV. Extraé el `.srt` con `ffmpeg` (ver
[Formatos y subtítulos](#formatos-y-subtítulos)).

**Los symlinks no se cargan**
Los symlinks que apuntan fuera de la carpeta seleccionada no son accesibles por seguridad.

---

## Tecnología

Angular 20 (standalone components, zoneless) · TypeScript · File System Access API ·
Geolocation API · IndexedDB · Open-Meteo API · wttr.in.

---

## Licencia y autor

MIT. Ver [LICENSE](LICENSE).

Hecho por [Lubonch](https://github.com/Lubonch).
