# Spec: folder-selection-and-scanning

## Purpose

Define la pantalla inicial de sintonía de `local-tv`, la validación de soporte de la File System Access API, el escaneo recursivo local de hasta dos directorios por sesión y la transición al reproductor de video.

## Requirements

### Requirement: Verificación de soporte de File System Access API

The system SHALL verificar la disponibilidad de `showDirectoryPicker` al iniciar la pantalla de selección de carpetas y bloquear la sintonía con un aviso explícito cuando el navegador no soporta la API.

#### Scenario: Navegador sin soporte de File System Access API

- **WHEN** el usuario abre la aplicación en un navegador donde `window.showDirectoryPicker` no está disponible
- **THEN** el sistema muestra el estado `SIN SEÑAL` con rol `alert` indicando que el navegador no soporta la selección de carpetas y que se requiere Chrome, Edge o un navegador basado en Chromium
- **AND** no muestra el botón `ELEGIR CARPETA`

### Requirement: Inicio limpio por sesión en la pantalla de sintonía

The system SHALL iniciar siempre desde cero en la pantalla `LOCAL TV` / `TU CANAL PERSONAL` sin restaurar automáticamente carpetas de sesiones anteriores al recargar la aplicación.

#### Scenario: Apertura inicial o recarga de la aplicación en navegador compatible

- **WHEN** el usuario carga o recarga la aplicación en un navegador compatible
- **THEN** el sistema muestra la pantalla de selección de carpetas en estado `SIN SEÑAL` con el botón `ELEGIR CARPETA`
- **AND** no inicia reproducción automática a partir de handles guardados en sesiones previas

### Requirement: Escaneo recursivo de videos locales y tolerancia a fallos

The system SHALL escanear recursivamente los directorios seleccionados en modo solo lectura filtrando archivos con extensiones de video soportadas (`.mp4`, `.mkv`, `.webm`, `.avi`, `.mov`, `.m4v`, `.wmv`, `.flv`, `.ogv`, `.3gp`, sin distinguir mayúsculas), informando el progreso y omitiendo archivos o subdirectorios inaccesibles sin abortar el escaneo completo.

#### Scenario: Escaneo con progreso y archivos inaccesibles

- **WHEN** el usuario selecciona una carpeta válida que contiene videos distribuidos en subdirectorios y algún archivo o subdirectorio inaccesible (por ejemplo, un symlink fuera de la carpeta)
- **THEN** el sistema muestra el estado `SINTONIZANDO…` con barra y porcentaje de progreso actualizados a medida que resuelve los archivos
- **AND** omite las entradas inaccesibles conservando los videos válidos encontrados

#### Scenario: Carpeta seleccionada sin videos accesibles

- **WHEN** el escaneo de las carpetas seleccionadas finaliza con cero videos accesibles
- **THEN** el sistema muestra el estado `SIN SEÑAL` con un mensaje de error indicando que no se encontraron videos y advirtiendo sobre la restricción de seguridad para symlinks externos
- **AND** habilita el botón `REINTENTAR`

### Requirement: Selección combinada de hasta dos carpetas y transición al reproductor

The system SHALL permitir combinar hasta dos carpetas locales en una sola playlist y pasar al reproductor de video cuando el usuario confirma continuar con la primera carpeta o completa la selección de la segunda.

#### Scenario: Selección de primera carpeta con opción de sumar una segunda

- **WHEN** el usuario selecciona una primera carpeta y se encuentra al menos un video
- **THEN** el sistema muestra el estado `EN SINTONÍA` con la cantidad total de videos encontrados
- **AND** ofrece las acciones `CONTINUAR CON <N> VIDEOS` y `AGREGAR SEGUNDA CARPETA`

#### Scenario: Continuar solo con la primera carpeta

- **WHEN** el usuario presiona `CONTINUAR CON <N> VIDEOS` tras escanear la primera carpeta
- **THEN** el sistema carga los videos escaneados en la playlist y transiciona a la vista del reproductor

#### Scenario: Sumar una segunda carpeta

- **WHEN** el usuario presiona `AGREGAR SEGUNDA CARPETA` y elige un segundo directorio válido
- **THEN** el sistema reescanea ambas carpetas combinando sus videos, carga automáticamente la playlist resultante y transiciona a la vista del reproductor

### Requirement: Cancelación y reintento de selección de carpetas

The system SHALL permitir cancelar un escaneo en curso limpiando el estado de carpetas y reintentar la selección sobre la última carpeta intentada cuando ocurre una cancelación del diálogo del sistema o un error.

#### Scenario: Cancelación durante el escaneo

- **WHEN** el usuario presiona `Cancelar` mientras el estado es `SINTONIZANDO…`
- **THEN** el sistema limpia los handles en memoria y almacenamiento, reinicia los contadores y vuelve al estado inicial `SIN SEÑAL`

#### Scenario: Reintento tras cancelar o fallar la selección de carpeta

- **WHEN** el selector nativo de carpetas se cierra sin elegir directorio o falla al escanear
- **THEN** el sistema muestra el estado `SIN SEÑAL` con el detalle del error y el botón `REINTENTAR`
- **AND** al presionar `REINTENTAR` vuelve a abrir el selector apuntando al último índice de carpeta intentado
