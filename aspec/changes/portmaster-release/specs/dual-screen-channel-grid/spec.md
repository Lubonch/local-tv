## ADDED Requirements

### Requirement: Dual-screen detection and configurable layout for RG DS

The system SHALL detectar automáticamente la topología de pantallas al iniciar (dos salidas independientes vía Wayland/X11, lienzo vertical apilado unificado o pantalla única) y permitir sobreescribir el modo y el orden superior/inferior mediante `config.ini` (`display_mode=auto|dual|stacked|single` y `swap_screens=false|true`) para garantizar compatibilidad con Anbernic RG DS / RG DS Plus en ROCKNIX y Bana Linux (BananaOS).

#### Scenario: Dual-screen device exposes two independent displays

- **WHEN** Local TV inicia en un dispositivo de doble pantalla con `display_mode=auto` y el sistema expone dos displays SDL2 activos
- **THEN** el sistema asigna la reproducción de video y el HUD a la pantalla superior y la grilla de canales persistente a la pantalla inferior

#### Scenario: Dual-screen device exposes a single stacked canvas

- **WHEN** el entorno gráfico (como ROCKNIX/Sway o Bana Linux) presenta ambas pantallas como un único lienzo vertical apilado o el usuario configura `display_mode=stacked`
- **THEN** el sistema divide la salida en viewport superior (video y HUD) y viewport inferior (grilla de canales persistente)

#### Scenario: Inverted display indices resolved via swap_screens

- **WHEN** un firmware asigna los conectores físicos en orden invertido (`DSI-1` inferior y `DSI-2` superior) y el usuario habilita `swap_screens=true` (o aplica el preset de CFW en `Local TV.sh`)
- **THEN** el sistema intercambia la asignación de pantalla superior e inferior sin requerir recompilación

### Requirement: Persistent bottom-screen channel grid with synchronized state

The system SHALL mantener visible e interactiva la grilla de canales en la pantalla inferior en dispositivos de doble pantalla mientras el video continúa reproduciéndose sin interrupciones en la pantalla superior, sincronizando en tiempo real el canal activo (`ON AIR`), número (`CANAL XX`), logo, tipo de fuente (`EN VIVO` para M3U) y título actual.

#### Scenario: Tuning a channel from the bottom screen grid via gamepad or touch

- **WHEN** el usuario selecciona un canal en la grilla de la pantalla inferior mediante toque táctil o navegando con D-pad/stick y confirmando con `A`
- **THEN** el sistema sintoniza inmediatamente ese canal en la pantalla superior y mueve el indicador `ON AIR` al canal recién seleccionado en la pantalla inferior

#### Scenario: Analog stick deadzone prevents phantom scrolling

- **WHEN** el dispositivo presenta leve deriva en el stick analógico (como se observa en handhelds bajo BananaOS)
- **THEN** el sistema ignora deflexiones por debajo de la zona muerta configurada (>= 40%) evitando el desplazamiento involuntario de la grilla

### Requirement: Single-screen OSD channel grid fallback

The system SHALL degradar automáticamente a una grilla de canales superpuesta (OSD) activable y ocultable por botón cuando se ejecuta en dispositivos PortMaster de una sola pantalla o cuando falla la inicialización de la segunda pantalla.

#### Scenario: Single-screen PortMaster handheld opens and closes OSD grid

- **WHEN** el sistema se ejecuta en una consola PortMaster de pantalla única y el usuario presiona el botón de grilla
- **THEN** el sistema despliega la grilla OSD sobre la pantalla principal permitiendo navegar y sintonizar canales con el gamepad, y la oculta al seleccionar un canal o presionar cancelar (`B` / `Esc`)

#### Scenario: Secondary display initialization failure degrades cleanly

- **WHEN** la creación de la ventana o superficie secundaria falla en tiempo de ejecución
- **THEN** el sistema registra el fallo en el log y continúa operando en modo pantalla única con grilla OSD sin cerrarse ni perder la reproducción de video
