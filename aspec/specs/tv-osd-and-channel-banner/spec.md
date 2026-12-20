# Spec: tv-osd-and-channel-banner

## Purpose

Define la estética de canal de televisión sobre el video: marca de agua persistente `LOCAL TV`, visibilidad y auto-ocultamiento de controles OSD, título del archivo actual, indicador de carga y banner transitorio `AHORA` al cambiar de canal.

## Requirements

### Requirement: Marca de agua persistente de canal

The system SHALL mostrar de forma permanente en pantalla la marca de agua `LOCAL TV` junto al indicador visual `onair-dot`, atenuándola cuando los controles OSD del reproductor están visibles.

#### Scenario: Atenuación de la marca de agua con controles visibles

- **WHEN** los controles del reproductor pasan a estado visible sin errores activos
- **THEN** la marca de agua `LOCAL TV` aplica el estado visual atenuado (`dimmed`) y recupera su opacidad habitual al ocultarse los controles

### Requirement: Controles OSD auto-ocultables sobre el video

The system SHALL mantener ocultos los controles del reproductor por defecto, revelarlos ante interacción de puntero o foco visible por teclado, y ocultarlos automáticamente tras 2,5 segundos de inactividad salvo cuando haya una interacción activa que deba retenerlos.

#### Scenario: Revelado temporal y auto-ocultamiento tras inactividad

- **WHEN** el usuario mueve el puntero sobre el reproductor, ingresa con el puntero o hace clic sobre el área no interactiva del video con los controles ocultos
- **THEN** el sistema muestra los controles OSD (botón de grilla de canales, control de volumen, botón `Cambiar carpeta`, título del video y barra de progreso)
- **AND** los oculta automáticamente tras 2,5 segundos si no hay nueva interacción, arrastre en la barra de progreso, foco visible por teclado (`:focus-visible`) en un control ni grilla de canales abierta

#### Scenario: Alternancia inmediata por clic sobre el video

- **WHEN** los controles OSD ya estaban visibles (sin haber sido revelados por un movimiento reciente menor a 500 ms) y el usuario hace clic sobre el área no interactiva del video
- **THEN** el sistema oculta los controles de inmediato

#### Scenario: Retención de controles durante arrastre o foco visible de teclado

- **WHEN** el usuario arrastra la barra de progreso o mantiene foco visible de teclado (`:focus-visible`) sobre un control interactivo del reproductor
- **THEN** el sistema suspende el temporizador de auto-ocultamiento hasta que el arrastre termina o el foco visible sale de los controles

### Requirement: Título del video en el overlay de controles

The system SHALL mostrar el nombre del video en reproducción sin su última extensión de archivo mientras los controles OSD estén visibles y no exista un error activo.

#### Scenario: Visualización del nombre limpio con controles visibles

- **WHEN** el video actual se llama `Capitulo.01.mp4`, los controles OSD están visibles y no hay error
- **THEN** el overlay de información muestra `Capitulo.01`
- **AND** desaparece cuando los controles se ocultan o cuando ocurre un error de señal

### Requirement: Banner transitorio de cambio de canal

The system SHALL mostrar un banner OSD con el rótulo `AHORA` y el nombre del archivo al cambiar de video mientras los controles estén ocultos, ocultándolo automáticamente tras ~2,5 segundos o de inmediato si el usuario abre controles o interactúa.

#### Scenario: Aparición y desaparición automática al cambiar de video con controles ocultos

- **WHEN** se carga un nuevo video mientras los controles OSD están ocultos
- **THEN** el sistema muestra el banner `AHORA` con el nombre del video y `role="status"` durante aproximadamente 2,5 segundos y luego lo retira del DOM tras la transición de salida

#### Scenario: Supresión o cierre inmediato del banner ante controles, grilla o error

- **WHEN** los controles OSD están visibles al cambiar de video, o bien el usuario revela controles, abre la grilla de canales, navega con `Shift+←`/`Shift+→` o se produce un error de reproducción
- **THEN** el sistema no muestra el banner o lo oculta inmediatamente para evitar superposiciones

### Requirement: Indicador OSD de sintonía durante carga de video

The system SHALL mostrar el rótulo `SINTONIZANDO…` sobre el reproductor mientras un archivo de video está cargando sin error activo.

#### Scenario: Carga inicial o cambio de pista

- **WHEN** el reproductor inicia la carga de un video y aún no recibió `loadeddata` ni `error`
- **THEN** el sistema muestra `SINTONIZANDO…` y lo retira en cuanto el video carga o falla
