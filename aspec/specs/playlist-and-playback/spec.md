# Spec: playlist-and-playback

## Purpose

Define la gestión de la playlist aleatoria continua, el historial de navegación, el ciclo de vida de Blob URLs, el audio/volumen, la barra de progreso, los atajos de teclado y el manejo de errores de reproducción en `local-tv`.

## Requirements

### Requirement: Reproducción aleatoria continua sin repetición por ciclo

The system SHALL mezclar la playlist al cargarla y reproducir videos de forma aleatoria continua sin repetir ningún video hasta haber reproducido todos los elementos del ciclo actual, momento en el cual reinicia el historial y vuelve a mezclar.

#### Scenario: Avance aleatorio sin repeticiones dentro de un ciclo

- **WHEN** la playlist contiene múltiples videos y el reproductor solicita el siguiente video al finalizar cada reproducción o mediante navegación
- **THEN** el sistema selecciona únicamente videos aún no reproducidos en el ciclo vigente
- **AND** al agotarse todos los videos de la playlist, limpia el historial del ciclo, vuelve a mezclar la lista y continúa la reproducción sin interrupción

### Requirement: Historial de reproducción y selección directa por índice

The system SHALL mantener un historial ordenado de videos reproducidos para volver al video anterior y permitir saltar directamente a un índice específico de la playlist preservando la coherencia del historial.

#### Scenario: Retroceso al video anterior

- **WHEN** se reproducen al menos dos videos y el usuario solicita el video anterior
- **THEN** el sistema retira el video actual del historial y vuelve a reproducir el elemento inmediato anterior
- **AND** si solo hay un video o ninguno en el historial, la solicitud no modifica el video en reproducción

#### Scenario: Selección directa de un video por índice

- **WHEN** se solicita un índice válido distinto al actual en la playlist
- **THEN** el sistema mueve ese índice al final del historial sin duplicarlo, actualiza el índice actual y emite el video seleccionado
- **AND** si el índice está fuera de rango, devuelve nulo sin alterar el estado actual

### Requirement: Ciclo de vida de Blob URLs y cambio de carpeta

The system SHALL reproducir cada archivo local mediante un Blob URL creado en el navegador, revocar el Blob URL anterior al cambiar de video o salir del reproductor, y recargar la aplicación para elegir nuevas carpetas.

#### Scenario: Cambio de video con liberación de Blob URL

- **WHEN** el reproductor pasa al siguiente video, al video anterior o a un canal elegido manualmente
- **THEN** el sistema revoca la URL de objeto del video previo antes de crear una nueva para el archivo seleccionado
- **AND** al finalizar un video (`ended`), carga automáticamente el siguiente

#### Scenario: Acción de cambiar carpeta desde el reproductor

- **WHEN** el usuario presiona `Cambiar carpeta` en los controles o en la pantalla de error
- **THEN** el sistema cancela cualquier salto automático pendiente, revoca el Blob URL activo y recarga la aplicación para volver al selector de carpetas

### Requirement: Control de volumen, silencio y persistencia

The system SHALL ofrecer control de volumen y silencio mediante botón de silencio, deslizador desplegable y atajos de teclado, persistiendo el estado en `localStorage` (`video-volume` y `video-muted`).

#### Scenario: Ajuste de volumen y silencio

- **WHEN** el usuario ajusta el deslizador de volumen, presiona `↑`/`↓` (paso de 5 dentro del rango `0..400`) o alterna silencio con el botón o la tecla `M`
- **THEN** el sistema actualiza el volumen del elemento de video (`0` cuando está silenciado), sincroniza `isMuted` si el volumen llega a `0` y guarda los valores en `localStorage`

#### Scenario: Restablecimiento de volumen al avanzar automáticamente o al siguiente video

- **WHEN** el reproductor carga el siguiente video mediante `loadNextVideo`
- **THEN** el sistema restablece el volumen a `100` antes de iniciar la reproducción del nuevo archivo

### Requirement: Barra de progreso interactiva y accesible

The system SHALL mostrar el tiempo transcurrido y la duración total formateados (`M:SS` o `H:MM:SS`), previsualizar el tiempo bajo el puntero y permitir desplazarse por clic, arrastre o teclado sobre un control accesible `role="slider"`.

#### Scenario: Seek por clic o arrastre del puntero

- **WHEN** el usuario hace clic o arrastra sobre la barra de progreso
- **THEN** el sistema actualiza `currentTime` del video proporcionalmente a la posición horizontal y notifica el estado de arrastre para impedir que los controles se oculten mientras se arrastra

#### Scenario: Seek por teclado sobre la barra de progreso

- **WHEN** el slider de progreso tiene foco y el usuario presiona `ArrowLeft`/`ArrowDown`, `ArrowRight`/`ArrowUp`, `PageDown`/`PageUp`, `Home` o `End`
- **THEN** el sistema desplaza la posición del video (±5 s con flechas, ±10 s con `Shift+Flechas` o `PageUp`/`PageDown`, inicio con `Home`, final con `End`) acotada entre `0` y la duración del video y detiene la propagación del evento

### Requirement: Atajos de teclado del reproductor

The system SHALL responder a atajos de teclado en el contenedor del reproductor sin interferir cuando el foco está en controles de edición de texto, el selector manual de ciudad o la grilla de canales abierta.

#### Scenario: Ejecución de atajos durante la reproducción

- **WHEN** el reproductor está activo, la grilla de canales está cerrada y el foco no está en un `input`, `textarea`, `select` ni en el selector de ciudad
- **THEN** `Espacio` alterna pausa/reproducción, `←`/`→` desplazan ±5 s, `J`/`L` desplazan ±10 s, `0`–`9` saltan al 0%–90%, `Shift+→`/`Shift+←` cambian al video siguiente/anterior, `↑`/`↓` ajustan el volumen ±5, `M` alterna silencio y `F` solicita pantalla completa sobre el contenedor de video

#### Scenario: Supresión de atajos dentro del selector de ciudad

- **WHEN** el usuario escribe o navega con teclado dentro del selector manual de ciudad
- **THEN** el reproductor ignora el evento de teclado y no ejecuta pausa, seek, cambio de volumen ni pantalla completa

### Requirement: Detección de códec H.265 y recuperación ante errores de reproducción

The system SHALL detectar videos cargados sin dimensiones de imagen como posible incompatibilidad H.265 y gestionar errores de carga mostrando `SIN SEÑAL` con salto automático acotado a menos de 3 fallos consecutivos.

#### Scenario: Video cargado sin dimensiones de imagen

- **WHEN** el elemento `<video>` emite `loadeddata` con `videoWidth === 0` o `videoHeight === 0`
- **THEN** el sistema detiene la carga y muestra el estado `SIN SEÑAL` indicando que el archivo parece estar codificado en H.265 y sugiriendo convertirlo a H.264

#### Scenario: Error de reproducción recuperable con salto automático

- **WHEN** el elemento `<video>` emite `error` y el conteo de errores consecutivos es menor a 3
- **THEN** el sistema oculta controles, banner y grilla, muestra `SIN SEÑAL` con las acciones `SIGUIENTE VIDEO` y `CAMBIAR CARPETA` y programa el avance automático al siguiente video tras 4 segundos
- **AND** una carga exitosa posterior reinicia el contador de errores consecutivos a `0`

#### Scenario: Límite de errores consecutivos alcanzado

- **WHEN** ocurren 3 errores consecutivos de reproducción sin ninguna carga exitosa intermedia
- **THEN** el sistema muestra `SIN SEÑAL` indicando demasiados errores consecutivos y cancela el salto automático dejando el control manual al usuario
