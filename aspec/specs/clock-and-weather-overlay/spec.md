# Spec: clock-and-weather-overlay

## Purpose

Define el rótulo de reloj en tiempo real y temperatura sobre el reproductor, la resolución jerárquica de ubicación (ciudad manual, geolocalización del navegador y fallback por IP), la cadena de proveedores de clima y el selector manual de ciudad.

## Requirements

### Requirement: Reloj en tiempo real y distintivo estacional en el rótulo TV

The system SHALL mostrar la hora local actualizada cada segundo en formato `HH:MM` (24 horas, sin segundos) dentro del rótulo TV del overlay, incluyendo un emoji estacional en fechas festivas configuradas y un `aria-label` accesible.

#### Scenario: Visualización de hora en vivo y etiqueta accesible

- **WHEN** el componente de overlay se monta en el reproductor
- **THEN** el sistema inicia el reloj con intervalo de 1 segundo, muestra `HH:MM` en `tv-label` y expone `aria-label` con la hora y la temperatura disponible o `temperatura no disponible`

#### Scenario: Distintivo estacional de Navidad y Año Nuevo

- **WHEN** la fecha local corresponde al 24 o 25 de diciembre, o bien al 31 de diciembre o 1 de enero
- **THEN** el rótulo TV antepone el emoji `🎄` para Navidad y `🎆` para Año Nuevo, omitiéndolo en cualquier otra fecha

### Requirement: Resolución jerárquica de ubicación y actualización horaria del clima

The system SHALL consultar el clima al iniciar el overlay y repetir la actualización cada hora, resolviendo la ubicación con prioridad para la ciudad manual guardada y, en su ausencia, compitiendo entre la geolocalización del navegador y la ubicación aproximada por IP con mejora posterior.

#### Scenario: Prioridad de la ciudad manual persistida

- **WHEN** existe una ciudad manual válida guardada en `localStorage` bajo `local_tv_manual_city`
- **THEN** el sistema utiliza directamente sus coordenadas y etiqueta para consultar el clima sin invocar geolocalización del navegador, servicios de IP ni geocodificación inversa

#### Scenario: Caída rápida a IP y mejora tardía con geolocalización precisa

- **WHEN** no hay ciudad manual guardada y la geolocalización del navegador no responde dentro de la ventana de gracia de 300 ms (o falla/es denegada/no está soportada)
- **THEN** el sistema consulta la ubicación aproximada por IP en `get.geojs.io` y, si falla, en `ipwho.is` (timeout de 5 s cada uno) para obtener el clima sin esperar el timeout de 4,5 s de geolocalización
- **AND** si la geolocalización precisa resuelve más tarde para la misma solicitud sin que se haya elegido una ciudad manual, el sistema vuelve a consultar el clima con las coordenadas precisas

### Requirement: Cadena de proveedores de clima, geocodificación inversa y estado no disponible

The system SHALL consultar Open-Meteo como fuente primaria en paralelo con geocodificación inversa no bloqueante (BigDataCloud), recurrir a `wttr.in` si Open-Meteo falla y publicar un estado no disponible (`--°`) cuando fallan la ubicación o todos los proveedores.

#### Scenario: Clima válido con Open-Meteo y geocodificación inversa resiliente

- **WHEN** Open-Meteo responde con temperatura válida dentro del timeout de 8 segundos
- **THEN** el sistema muestra la temperatura redondeada con 1 decimal (`XX.0°`), el ícono SVG monocromático correspondiente al código WMO (`weatherCode >= 0`) y detalles accesibles con sensación térmica y ubicación
- **AND** si BigDataCloud falla o excede los 4 segundos, el sistema mantiene la temperatura válida usando el nombre aproximado por IP o `Tu ubicación`

#### Scenario: Respaldo con wttr.in tras fallo de Open-Meteo

- **WHEN** Open-Meteo falla pero `wttr.in` responde con una temperatura numérica válida
- **THEN** el sistema publica el clima válido sin ícono SVG (`weatherCode: -1`) y limpia cualquier estado de indisponibilidad

#### Scenario: Fallo de ubicación o de todas las APIs de clima

- **WHEN** fallan la geolocalización y ambos servicios de IP, o bien fallan tanto Open-Meteo como `wttr.in`
- **THEN** el sistema publica el estado no disponible (`isFallback: true`, temperatura centinela `999` representada en pantalla como `--°`) y clasifica el motivo como `no-location` o `weather-unavailable` respectivamente

### Requirement: Selector manual de ciudad con búsqueda y persistencia

The system SHALL abrir automáticamente el selector manual de ciudad cuando el clima pasa a estado no disponible, mantenerlo accesible mientras no haya clima o exista una ciudad manual activa, buscar hasta 5 ciudades en Open-Meteo Geocoding API con debounce de 300 ms y permitir guardar o quitar la ciudad sin activar atajos del reproductor.

#### Scenario: Apertura automática ante fallo y mensajes contextuales coherentes

- **WHEN** el clima pasa a estado no disponible (`no-location` o `weather-unavailable`) sin una ciudad manual activa
- **THEN** el sistema abre automáticamente el panel `UBICACIÓN DEL CLIMA`, enfoca el campo de búsqueda y muestra el mensaje guía acorde al motivo
- **AND** si existe una ciudad manual activa, el panel muestra `Usando: <ciudad>` y el botón `QUITAR CIUDAD GUARDADA`, ocultando cualquier mensaje guía de fallo de ubicación o clima

#### Scenario: Búsqueda debounced y navegación por teclado aislada del reproductor

- **WHEN** el usuario escribe un término no vacío en el buscador de ciudades y navega con `ArrowDown`, `ArrowUp`, `Enter` o `Escape`
- **THEN** el sistema realiza la búsqueda tras 300 ms en `geocoding-api.open-meteo.com/v1/search` (`count=5`, `language=es`), descarta consultas vacías o respuestas desactualizadas, muestra estados de carga/sin resultados/error y detiene la propagación de eventos de teclado para no disparar atajos del reproductor

#### Scenario: Selección y eliminación de la ciudad manual

- **WHEN** el usuario elige un resultado de la lista
- **THEN** el sistema guarda la ciudad en `localStorage` (`local_tv_manual_city`), cierra el panel, limpia el motivo de fallo y consulta el clima para esa ciudad inmediatamente
- **AND** cuando el usuario presiona `QUITAR CIUDAD GUARDADA`, elimina la clave de `localStorage` y reinicia la resolución automática de ubicación y clima
