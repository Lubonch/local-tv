# Local TV

Tu canal personal de videos: reproduce de forma continua y aleatoria los archivos de tu
computadora, con un overlay de hora y temperatura al estilo de los canales de televisión.

**Sitio en vivo:** https://lubonch.github.io/local-tv/

---

## ¿Qué es esto?

Local TV es una aplicación web (SPA) construida con Angular 20 que convierte una carpeta de
videos local en un "canal" que se reproduce sin interrupciones. Usa la
[File System Access API](https://developer.mozilla.org/es/docs/Web/API/File_System_Access_API)
para leer tus archivos directamente desde el navegador: **ningún video se sube a un servidor**,
todo el procesamiento ocurre en tu equipo.

Pensada para dejar de fondo mientras trabajás, estudiás o descansás.

---

## Características

- **Reproducción aleatoria continua**: mezcla los videos y pasa al siguiente automáticamente.
- **Hasta dos carpetas**: combiná dos directorios en una sola playlist.
- **Overlay de hora y clima**: reloj en tiempo real y temperatura según tu ubicación.
- **Recuerda tus carpetas**: guarda los permisos en IndexedDB para no re-seleccionarlas.
- **Atajos de teclado**: control total sin mouse.
- **Barra de progreso y control de volumen**: navegación y audio a mano.
- **Subtítulos**: pistas embebidas (MP4/WebM) y archivos `.srt` junto al video.
- **Pantalla completa**: modo inmersivo para ver como un canal real.
- **Interfaz minimalista y oscura**: orientada a no distraer del contenido.

---

## Requisitos

- Node.js 20 o superior y npm.
- Un navegador basado en Chromium (Chrome, Edge o Brave) con soporte para
  File System Access API.
- Conexión a internet solo para el clima (el video funciona offline).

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

## Scripts

| Comando | Descripción |
|---------|-------------|
| `npm start` | Servidor de desarrollo en `http://localhost:4200`. |
| `npm run build` | Build de producción (salida en `dist/local-tv/browser`). |
| `npm run build:prod` | Build de producción con `base-href /local-tv/` (usado por el deploy). |
| `npm run deploy` | Build de producción y copia el resultado a `docs/`. |
| `npm run serve:prod` | Sirve el build de `dist/local-tv/browser` en `http://localhost:8080`. |
| `npm run watch` | Build en modo desarrollo con recarga. |
| `npm test` | Tests unitarios con Karma + Jasmine. |

---

## Controles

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

**Nota sobre MKV:** los navegadores no pueden leer subtítulos embebidos en MKV. Para usarlos,
extraelos a `.srt` o convertí el archivo:

```bash
ffmpeg -i video.mkv -map 0:s:0 subtitles.srt
# o convertir a MP4 conservando el video:
ffmpeg -i video.mkv -c copy video.mp4
```

### H.265 / HEVC

Si escuchás audio pero no ves imagen, el video probablemente esté codificado en H.265, que la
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

La app usa tu ubicación para mostrar la temperatura y se actualiza **cada hora** para no
sobrecargar las APIs gratuitas. El sistema de respaldo tiene dos fuentes, sin API keys:

1. [Open-Meteo](https://open-meteo.com/) (primaria).
2. [wttr.in](https://wttr.in/) (respaldo).

Si ambas fallan, el overlay muestra `--°C`. Si no ves temperatura, verificá que hayas permitido
la geolocalización.

---

## Despliegue

El despliegue automático está configurado en `.github/workflows/deploy.yml`. Al hacer push a
`main`, GitHub Actions instala dependencias (`npm ci`), ejecuta `npm run build:prod` y publica
`dist/local-tv/browser` en GitHub Pages.

### Deploy manual (espejo en `docs/`)

El repositorio conserva además un build estático en `docs/`, útil como espejo o para publicar
desde una rama. Para regenerarlo:

```bash
npm run deploy
git add docs/
git commit -m "Deploy to GitHub Pages"
git push origin main
```

La app queda publicada en: https://lubonch.github.io/local-tv/

---

## Estructura del proyecto

```
src/
├── app/
│   ├── components/
│   │   ├── overlay/               # Hora y clima sobre el video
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
├── styles.css                     # Estilos globales
└── index.html                     # HTML raíz
docs/                              # Build estático (espejo de GitHub Pages)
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
No. El clima funciona con Open-Meteo y wttr.in, ambas gratuitas y sin registro.

**¿Funciona sin internet?**
Sí, salvo la temperatura. La reproducción de videos es totalmente local.

**¿Se suben mis videos a algún servidor?**
No. Todo se lee y reproduce localmente en tu navegador.

**¿Guarda mi carpeta?**
Sí, usando IndexedDB. No funciona en modo incógnito.

**¿No aparece la temperatura?**
Verificá que hayas permitido la geolocalización.

**¿Cuántos videos soporta?**
Miles: escanea recursivamente todas las subcarpetas seleccionadas.

---

## Tecnología

Angular 20 (standalone components, zoneless) · TypeScript · File System Access API ·
Geolocation API · IndexedDB · Open-Meteo API · wttr.in.

---

## Licencia

MIT. Ver [LICENSE](LICENSE).

---

## Autor

[Lubonch](https://github.com/Lubonch)
