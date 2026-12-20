# Spec: channel-grid-osd

## Purpose

Define la grilla de canales OSD estilo guía de TV: apertura modal, numeración de canales, marca `ON AIR`, navegación accesible por teclado, aislamiento de atajos del reproductor y cambio de canal en vivo.

## Requirements

### Requirement: Apertura y listado numerado de la grilla de canales

The system SHALL permitir abrir una grilla modal de canales desde el botón de tres líneas en los controles OSD (cuando no hay error y la playlist tiene videos), listando todos los videos en el orden actual de la playlist como canales numerados y destacando el canal en emisión.

#### Scenario: Visualización de canales con formato y marca ON AIR

- **WHEN** el usuario presiona el botón `Abrir grilla de canales` con una playlist cargada y sin error de reproducción
- **THEN** el sistema abre un diálogo modal (`role="dialog"`, `aria-modal="true"`) con encabezado `GRILLA` / `CANALES` y un listado (`role="listbox"`) que muestra cada video como `CANAL 01`, `CANAL 02`… con su título sin extensión de video reconocida
- **AND** resalta únicamente el canal en reproducción con el distintivo `ON AIR`, `aria-selected="true"` y `aria-current="true"`

#### Scenario: Apertura ignorada sin playlist o con error activo

- **WHEN** el reproductor tiene un error activo o la playlist está vacía
- **THEN** el sistema no abre la grilla de canales

### Requirement: Coordinación de la grilla con controles, banner y atajos del reproductor

The system SHALL mantener visibles los controles OSD, ocultar el banner de canal y deshabilitar los atajos del reproductor (excepto `Escape`) mientras la grilla de canales permanezca abierta.

#### Scenario: Suspensión de auto-ocultamiento y atajos con grilla abierta

- **WHEN** la grilla de canales está abierta y transcurre el tiempo habitual de auto-ocultamiento o el usuario presiona atajos del reproductor como `ArrowRight` o `Espacio` fuera de las opciones
- **THEN** los controles OSD permanecen visibles, el banner `AHORA` permanece oculto y el reproductor no ejecuta seek ni otros atajos de reproducción

### Requirement: Navegación accesible por teclado y gestión de foco en la grilla

The system SHALL enfocar el canal actual al abrir la grilla, ofrecer navegación por teclado completa dentro del diálogo con roving `tabindex` y trampa de `Tab`, y restaurar el foco al botón disparador al cerrar.

#### Scenario: Navegación por flechas, Home, End y Tab

- **WHEN** la grilla de canales se abre
- **THEN** el foco inicial se posiciona en la opción del canal actual (o en la primera opción si ninguno es actual)
- **AND** `ArrowDown`/`ArrowRight` avanzan a la siguiente opción envolviendo al inicio, `ArrowUp`/`ArrowLeft` retroceden envolviendo al final, `Home`/`End` saltan al primer y último canal, y `Tab`/`Shift+Tab` ciclan el foco únicamente entre el botón de cierre y las opciones de canal

#### Scenario: Cierre por Escape, botón de cierre o backdrop

- **WHEN** el usuario presiona `Escape`, hace clic en el botón `Cerrar grilla de canales` o hace clic sobre el backdrop exterior
- **THEN** el sistema cierra la grilla, devuelve el foco al botón de grilla de canales en los controles y reactiva el temporizador de auto-ocultamiento de controles

### Requirement: Sintonía de canal desde la grilla

The system SHALL sintonizar el canal elegido actualizando la playlist cuando difiere del actual y cerrar la grilla sin recargar la reproducción cuando se elige el canal ya activo.

#### Scenario: Selección de un canal diferente al actual

- **WHEN** el usuario hace clic o activa con `Enter`/`Espacio` un canal distinto al que está en emisión
- **THEN** el sistema actualiza el índice activo en la playlist, cierra la grilla devolviendo el foco al botón disparador, revoca la URL anterior y comienza a reproducir el video seleccionado

#### Scenario: Selección del canal que ya está en emisión

- **WHEN** el usuario selecciona el canal marcado como actual (`ON AIR`)
- **THEN** el sistema cierra la grilla devolviendo el foco al botón disparador sin recargar el video ni crear un nuevo Blob URL
