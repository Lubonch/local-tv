## ADDED Requirements

### Requirement: Optional per-channel local logo display in TV HUD

The system SHALL cargar y mostrar únicamente logos locales — el archivo opcional `logo.png` dentro de la subcarpeta de cada canal local o un archivo PNG local resuelto para canales M3U (ruta local en `tvg-logo` o `channels/logos/<canal>.png`), sin realizar descargas HTTP/HTTPS remotas — preservando su relación de aspecto dentro de límites seguros y usando el watermark `LOCAL TV` como respaldo cuando no exista o no pueda leerse.

#### Scenario: Local channel with valid logo.png

- **WHEN** el usuario sintoniza un canal local cuya subcarpeta contiene un archivo `logo.png` válido
- **THEN** el sistema renderiza ese logo en la esquina del HUD del canal sin deformar su relación de aspecto ni obstruir el centro del video

#### Scenario: M3U channel with remote tvg-logo URL does not perform network image fetch

- **WHEN** una entrada M3U declara un atributo `tvg-logo` con una URL remota (`http://` o `https://`) y no existe un archivo PNG local correspondiente
- **THEN** el sistema omite la descarga HTTP de la imagen y muestra limpiamente el watermark o badge estándar `LOCAL TV`

#### Scenario: Channel without logo.png or with corrupt PNG file

- **WHEN** el canal sintonizado no tiene logo local o el archivo PNG está dañado
- **THEN** el sistema omite el logo sin errores visibles y muestra el watermark estándar `LOCAL TV` con el punto `ON AIR`

### Requirement: TV-style clock, temperature, and channel switch banner

The system SHALL mostrar de forma legible y minimalista (tipografía de alto contraste con sombra/contorno oscuro, sin tarjetas opacas ni blur sobre el video) el reloj local (`HH:MM`) y la temperatura (`XX°` o `--°`) junto con un banner transitorio `AHORA` al cambiar de canal o de video.

#### Scenario: Channel switch banner appears briefly and auto-hides

- **WHEN** el usuario cambia de canal o comienza un nuevo video dentro del canal actual
- **THEN** el sistema muestra brevemente el banner `AHORA` con el número/nombre del canal y el título del contenido en reproducción y lo oculta automáticamente tras unos segundos

#### Scenario: Local clock operates unconditionally offline

- **WHEN** la consola no tiene conexión a internet ni ubicación configurada
- **THEN** el sistema continúa mostrando la hora local del sistema en formato `HH:MM` actualizada en tiempo real

### Requirement: Offline-first weather resolution without browser geolocation

The system SHALL resolver la temperatura en un hilo de fondo no bloqueante sin requerir API keys ni Geolocation API del navegador, priorizando ciudad o coordenadas definidas en `config.ini`, usando ubicación aproximada por IP (`get.geojs.io` → `ipwho.is`) y proveedores de clima (`api.open-meteo.com` → `wttr.in`) con refresco horario, y degradando limpiamente a `--°` sin conexión.

#### Scenario: Manual city or coordinates configured in config.ini

- **WHEN** el usuario especifica una ciudad o coordenadas (`weather_lat`, `weather_lon`) en `config.ini` y hay acceso a internet
- **THEN** el sistema consulta el clima directamente para esa ubicación sin depender de geolocalización por IP

#### Scenario: Offline console or unreachable weather providers

- **WHEN** la consola está desconectada de Wi-Fi o fallan las consultas de ubicación por IP y de clima
- **THEN** el sistema nunca bloquea la reproducción ni muestra diálogos intrusivos, conserva temporalmente la última lectura en caché si es reciente o degrada a `HH:MM  --°` y reintenta en el siguiente ciclo horario
