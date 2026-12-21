## ADDED Requirements

### Requirement: Folder-based local channel discovery

The system SHALL escanear un directorio raíz de canales configurable (`localtv/channels/` dentro del port por defecto, sobreescribible mediante `config.ini` o variable de entorno) y registrar cada subcarpeta inmediata que contenga al menos un archivo de video compatible como un canal local independiente cuyo nombre corresponda al nombre de la subcarpeta.

#### Scenario: Subfolders become distinct local channels

- **WHEN** el usuario coloca subcarpetas como `Dibujos/`, `Peliculas/` y `Musica/` dentro del directorio raíz de canales con archivos de video en su interior (incluyendo subdirectorios anidados)
- **THEN** el sistema crea un canal independiente por cada subcarpeta con nombre igual al de la carpeta y agrupa recursivamente todos sus archivos de video compatibles dentro de la playlist de ese canal

#### Scenario: Empty or unreadable channel subfolders are skipped safely

- **WHEN** el directorio raíz contiene una subcarpeta sin archivos de video compatibles o con permisos de lectura fallidos
- **THEN** el sistema omite esa subcarpeta sin abortar el escaneo y registra el resto de canales válidos

#### Scenario: Custom root channels path via config or environment

- **WHEN** el usuario define una ruta personalizada en `config.ini` o mediante la variable de entorno `LOCALTV_CHANNELS_DIR` (por ejemplo una ruta en tarjeta SD)
- **THEN** el sistema escanea esa ruta en lugar de `channels/` por defecto

### Requirement: M3U and M3U8 streaming playlist discovery

The system SHALL detectar y parsear archivos `.m3u` y `.m3u8` ubicados en el directorio raíz de canales (o en la subcarpeta `playlists/`) para incorporar sus entradas de streaming como canales en la misma grilla que los canales locales.

#### Scenario: Extended M3U playlist entries with metadata

- **WHEN** existe un archivo `.m3u` o `.m3u8` con encabezado `#EXTM3U` y entradas `#EXTINF` que incluyen título visible y atributos opcionales (`tvg-name`, `tvg-logo`, `group-title`) seguidos por una URL de stream
- **THEN** el sistema crea un canal de tipo streaming por cada entrada válida conservando su título, URL y metadatos de grupo, resolviendo `tvg-logo` únicamente cuando apunta a un archivo local existente (sin descargar URLs HTTP/HTTPS remotas)

#### Scenario: Simple URL-list M3U resilience

- **WHEN** un archivo `.m3u` o `.m3u8` contiene líneas con URLs sin metadatos `#EXTINF` o incluye líneas vacías, comentarios y entradas malformadas
- **THEN** el sistema incorpora cada URL válida con un nombre derivado de la ruta/archivo e ignora las líneas inválidas sin fallar la carga del resto de canales

### Requirement: Unified channel lineup and empty-state guidance

The system SHALL unificar canales locales y canales provenientes de listas M3U en una sola lista determinista con numeración correlativa (`CANAL 01`, `CANAL 02`, …) y mostrar un estado `SIN SEÑAL` informativo cuando no exista ningún canal reproducible.

#### Scenario: Deterministic unified numbering across local and streaming channels

- **WHEN** coexisten subcarpetas de canales locales y entradas de archivos `.m3u`/`.m3u8`
- **THEN** el sistema ordena la lista de forma determinista y asigna números consecutivos `CANAL 01`..`CANAL NN` accesibles desde el mismo flujo de zapping y grilla

#### Scenario: No local channels or M3U streams found

- **WHEN** el directorio raíz de canales no existe, está vacío o no contiene videos ni streams válidos
- **THEN** el sistema inicia sin cerrarse, muestra el estado `SIN SEÑAL` e indica la ruta configurada donde colocar carpetas de canales o archivos `.m3u`/`.m3u8`
