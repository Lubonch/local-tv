## ADDED Requirements

### Requirement: PortMaster native runtime lifecycle and web preservation

The system SHALL ejecutarse como aplicación nativa de PortMaster para dispositivos Linux ARM64 (`aarch64`) integrándose con el entorno estándar de PortMaster (`control.txt`, `mod_${CFW_NAME}.txt`, `get_controls`, `$sdl_controllerconfig`) sin alterar el código, el build ni el comportamiento de la versión web existente en Angular.

#### Scenario: Standard PortMaster launch and clean exit

- **WHEN** el usuario lanza Local TV desde el menú de PortMaster y luego presiona la combinación de salida (`SELECT + START` en gamepad o `Esc` en teclado)
- **THEN** el sistema libera el reproductor, restaura el estado de pantalla/entrada y termina con código de salida limpio regresando al frontend del sistema operativo

#### Scenario: Existing Angular web version remains unchanged

- **WHEN** se incorpora la edición PortMaster en el repositorio
- **THEN** el build web (`npm run build:prod`), las pruebas web existentes y el despliegue a GitHub Pages (`.github/workflows/deploy.yml`) continúan funcionando exactamente igual que antes

### Requirement: Continuous TV-like playback per local channel

The system SHALL reproducir de forma continua y aleatoria los videos pertenecientes al canal local activo, avanzando automáticamente al siguiente archivo al finalizar y omitiendo archivos dañados o no decodificables sin interrumpir la sesión.

#### Scenario: Automatic continuous shuffle within active local channel

- **WHEN** el usuario sintoniza un canal local con múltiples archivos de video y finaliza el video en curso
- **THEN** el sistema inicia automáticamente el siguiente video del ciclo aleatorio del mismo canal sin repetir archivos hasta completar el ciclo

#### Scenario: Unreadable local video file is skipped gracefully

- **WHEN** un archivo dentro de un canal local está corrupto o no puede decodificarse
- **THEN** el sistema registra el fallo en el log del port y avanza automáticamente al siguiente video reproducible del canal (o muestra `SIN SEÑAL` si ningún archivo del canal es reproducible)

### Requirement: Live M3U stream playback with non-blocking failure handling

The system SHALL reproducir canales de tipo streaming provenientes de archivos `.m3u`/`.m3u8` mostrando el estado `SINTONIZANDO…` durante la conexión/buffering y degradando a `SIN SEÑAL` ante fallos o timeouts de red sin bloquear el zapping hacia otros canales.

#### Scenario: Successful M3U stream tuning

- **WHEN** el usuario sintoniza un canal M3U con conexión disponible y stream activo
- **THEN** el sistema muestra `SINTONIZANDO…` hasta recibir video/audio y comienza la reproducción continua del stream

#### Scenario: Offline or dead M3U stream does not freeze the app

- **WHEN** el usuario sintoniza un canal M3U sin conexión a internet o cuya URL expira o responde error
- **THEN** el sistema muestra un estado `SIN SEÑAL` no bloqueante y permite cambiar inmediatamente a cualquier otro canal local o M3U cancelando el intento en curso

### Requirement: Handheld-first zapping and playback controls

The system SHALL proveer controles optimizados para gamepad (más teclado y táctil cuando aplique) para realizar zapping cíclico entre canales (`CH+` / `CH-`), cambiar de video dentro del canal local actual, pausar/reanudar y ajustar volumen.

#### Scenario: Cyclic channel zapping via gamepad

- **WHEN** el usuario acciona `CH+` (siguiente canal) estando en el último canal de la grilla o `CH-` (canal anterior) estando en el primero
- **THEN** el sistema realiza salto cíclico hacia el primer o último canal respectivamente, actualiza la reproducción de inmediato y sincroniza la grilla y el HUD

#### Scenario: Skipping video within a local channel

- **WHEN** el usuario acciona siguiente o anterior video mientras reproduce un canal local
- **THEN** el sistema cambia al siguiente o anterior video dentro del mismo canal sin abandonar el canal activo
