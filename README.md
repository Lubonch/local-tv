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
- [Formatos compatibles](#formatos-compatibles)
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
- **Grilla de canales:** el botón de tres líneas en los controles abre una guía estilo TV con
  todos los videos de la playlist como canales (`CANAL 01`, `CANAL 02`…), el actual resaltado
  `ON AIR` y navegación por teclado.
- **Pantalla de sintonía:** estados `SIN SEÑAL`, `SINTONIZANDO…` y `EN SINTONÍA` al elegir
  carpetas.
- **Selección de carpetas por sesión:** elegí hasta dos carpetas cada vez que abrís la app; no
  se recuerdan entre recargas.
- **Atajos de teclado:** control total sin mouse.
- **Clima sin fricción:** geolocalización o ubicación aproximada por IP, y selector manual de
  ciudad (guardado en el navegador) si no se pudo ubicar automáticamente.
- **Barra de progreso y volumen:** navegación y audio a mano.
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
2. Permití la geolocalización (para la temperatura). Si la denegás o falla, la app usa una
   ubicación aproximada por IP y, si tampoco está disponible, podés elegir tu ciudad a mano.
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
| `npm test` | Ejecuta `ng test` (Karma + Jasmine en modo watch). Para una corrida única headless: `npx ng test --watch=false --browsers=ChromeHeadless`. |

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
| `F` | Pantalla completa |
| `Esc` | Salir de pantalla completa |

En el selector manual de ciudad (cuando el clima no está disponible): escribí el nombre de la
ciudad, movete con `↑`/`↓`, elegí con `Enter` y cerrá con `Esc`. Los atajos del reproductor no
interfieren mientras escribís o navegás el selector.

Con la **grilla de canales** abierta: `↑`/`↓` o `←`/`→` recorren los canales, `Home`/`End`
saltan al primero o al último, `Enter` o `Espacio` sintoniza el canal elegido y `Esc` cierra la
grilla devolviendo el foco al botón.

---

## Formatos compatibles

Se reproducen los formatos que soporte el navegador: MP4, MKV, WebM, AVI, MOV, M4V, etc.
**Recomendado:** MP4 con H.264 para la mejor compatibilidad.

La app no incluye reproducción ni carga de subtítulos (ni pistas embebidas ni archivos `.srt`).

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
sobrecargar las APIs gratuitas.

**Ubicación automática.** Al iniciar se consulta la geolocalización del navegador y, si no hay
respuesta rápida, se lanza en paralelo la **ubicación aproximada por IP** a
[get.geojs.io](https://get.geojs.io/) y, si falla, a [ipwho.is](https://ipwho.is/). Si el permiso
está denegado, no está soportado o falla, la IP resuelve la temperatura de inmediato (sin esperar
el timeout de geolocalización, acotado a 4,5 s). Si después llega una posición precisa del
navegador, el clima se vuelve a consultar con esas coordenadas para mejorarla.

**Ciudad manual.** Si fallan tanto la geolocalización como el fallback por IP, el overlay muestra
`HH:MM  --°` y abre el selector `ELEGIR CIUDAD`. La búsqueda usa la API de geocodificación de
[Open-Meteo](https://open-meteo.com/en/docs/geocoding-api)
(`geocoding-api.open-meteo.com/v1/search?name=…&count=5&language=es&format=json`) y permite
elegir entre hasta 5 resultados. La ciudad elegida (nombre + coordenadas) se guarda en
`localStorage` (`local_tv_manual_city`) y pasa a ser la ubicación preferida en las próximas
consultas y recargas. Podés cambiarla desde el botón `CIUDAD: … CAMBIAR` o quitarla con
`QUITAR CIUDAD GUARDADA` para volver a la ubicación automática. El selector se puede cerrar con
`Esc`/`CERRAR` y reabrir con el botón `ELEGIR CIUDAD`, sin bloquear los controles del video.

**Fuentes de clima** (todas gratuitas y sin API keys):

1. [Open-Meteo](https://open-meteo.com/) (primaria).
2. [wttr.in](https://wttr.in/) (respaldo).

El nombre del lugar se resuelve con la geocodificación inversa de
[BigDataCloud](https://www.bigdatacloud.com/) (también sin key); si esa consulta falla, se
muestra la ciudad/región aproximada por IP, la ciudad manual o `Tu ubicación`, sin afectar la
temperatura. Con ciudad manual se usa directamente su nombre, sin geocodificación inversa.

Si ambas fuentes de clima fallan, el overlay muestra `HH:MM  --°` y queda disponible el selector
manual de ciudad.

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
│   │   ├── channel-grid/          # Grilla de canales estilo guía de TV
│   │   ├── video-info-overlay/    # Nombre del video actual
│   │   ├── video-progress-bar/    # Barra de progreso y seek
│   │   ├── volume-control/        # Control de volumen
│   │   ├── weather-icon/          # Íconos SVG del clima
│   │   └── random-mode-indicator/ # Indicador de modo aleatorio
│   ├── services/
│   │   ├── clock.service.ts       # Reloj en tiempo real
│   │   ├── weather.service.ts     # Clima (Open-Meteo + wttr.in, geoloc/IP en carrera y ciudad manual)
│   │   ├── file-system.service.ts # File System Access API
│   │   ├── playlist.service.ts    # Playlist y reproducción aleatoria
│   │   ├── storage.service.ts     # Guardado de handles en IndexedDB (sin restauración)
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
No entre sesiones: al recargar la app tenés que volver a seleccionarla. El selector parte de
cero cada vez.

**¿Cuántos videos soporta?**
Miles: escanea recursivamente todas las subcarpetas seleccionadas.

**¿Puedo usarla en el celular?**
La interfaz es responsive, pero la File System Access API requiere un navegador basado en
Chromium de escritorio (o Chromium para Android con soporte).

---

## Solución de problemas

**No aparece la temperatura**
La app funciona con o sin permiso de geolocalización: si no se concede, usa una ubicación
aproximada por IP. Verificá tener conexión a internet y que la app se sirva en contexto seguro
(HTTPS o `localhost`). Si tampoco hubo ubicación por IP, elegí tu ciudad en el selector manual.

**El overlay muestra `--°` y aparece `ELEGIR CIUDAD`**
No se pudo obtener ubicación (geolocalización e IP) o fallaron las APIs de clima (Open-Meteo y
wttr.in). Buscá y elegí tu ciudad en el selector: queda guardada en el navegador y se usa como
ubicación preferida. También se reintenta automáticamente cada hora.

**No puedo seleccionar la carpeta**
Usá Chrome/Edge actualizado y asegurate de estar en `https://` o `http://localhost`. La File
System Access API no funciona en contextos inseguros ni en Firefox.

**Se escucha el audio pero no se ve la imagen**
El video puede estar en H.265/HEVC. Convertilo a H.264 (ver [H.265 / HEVC](#h265--hevc)).

**Los symlinks no se cargan**
Los symlinks que apuntan fuera de la carpeta seleccionada no son accesibles por seguridad.

---

## Tecnología

Angular 20 (standalone components, zoneless) · TypeScript · File System Access API ·
Geolocation API · Open-Meteo API · wttr.in.

---

## Licencia y autor

MIT. Ver [LICENSE](LICENSE).

Hecho por [Lubonch](https://github.com/Lubonch).
