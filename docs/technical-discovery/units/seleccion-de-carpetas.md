---
node: units/seleccion-de-carpetas
kind: dossier
read_when: preguntas sobre la pantalla inicial de sintonía, File System Access API, escaneo de carpetas o persistencia de handles
covers: [folder-selector, file-system, storage, symlinks]
sources: ["src/app/components/folder-selector/**", "src/app/services/file-system.service.ts", "src/app/services/storage.service.ts"]
sourcesSha: '2e3ec471e181ff8a93f8e4eeaad33cec77131618f7215b905ffe384efef9e454'
generatedAt: '2026-12-20T20:16:43.245Z'
pluginVersion: '0.43.0'
skillVersion: '2.3'
---

# Selección de carpetas y escaneo local

## Propósito

Resuelve el acceso local a hasta dos directorios de videos del usuario mediante la File System Access API, informando estados de sintonía (`SIN SEÑAL`, `SINTONIZANDO…`, `EN SINTONÍA`) y cargando la lista final en `PlaylistService` para iniciar el reproductor (`observado`).

## Recorrido relevante

1. `FolderSelectorComponent.ngOnInit()` consulta `FileSystemService.isSupported()` (`'showDirectoryPicker' in window`). Si no hay soporte, muestra alerta `SIN SEÑAL` sin acción de selección.
2. En navegadores compatibles, parte siempre de cero en `SIN SEÑAL` (sin restaurar handles previos).
3. `onSelectFolder(index)` llama a `FileSystemService.selectFolder(index)` (`showDirectoryPicker({ mode: 'read' })`), guarda el handle en `StorageService` (`IndexedDB` `LocalTVDB`) y ejecuta `scanForVideos()` sobre las carpetas seleccionadas.
4. `FileSystemService.collectVideoEntries()` recorre subdirectorios recursivamente, filtra por 10 extensiones de video (`.mp4`, `.mkv`, `.webm`, `.avi`, `.mov`, `.m4v`, `.wmv`, `.flv`, `.ogv`, `.3gp`), ignora archivos o subdirectorios inaccesibles y reporta progreso `30%..90%`.
5. Al terminar la carpeta 1 con `videos.length > 0`, ofrece `CONTINUAR CON N VIDEOS` (`onSkipSecondFolder`) o `AGREGAR SEGUNDA CARPETA` (`onSelectSecondFolder`). Al elegir la segunda, reescanea ambas y llama automáticamente a `finalizeSelection()` → `PlaylistService.loadPlaylist(videos)`, lo que cambia `App.showFolderSelector` a `false`.

## Reglas, contratos y riesgos

- **Sin restauración entre recargas**: `tryLoadSavedFolders()` es intencionalmente un no-op; los handles se escriben/limpian en `StorageService` pero nunca se reabren automáticamente al cargar la app.
- **Symlinks externos**: por seguridad del navegador, `entry.handle.getFile()` o subdirectorios fuera del árbol seleccionado fallan; el escaneo los omite con `console.warn` sin abortar si hay otros videos válidos.
- **Reintento y cancelación**: `retrySelection()` recuerda `lastAttemptedFolder`; `cancelLoading()` limpia handles tanto en `FileSystemService` como en `StorageService`.

## Paths clave

| Path | Rol |
| --- | --- |
| `src/app/components/folder-selector/folder-selector.ts` | Máquina de estados de sintonía, progreso, cancelación y flujo de 1 o 2 carpetas |
| `src/app/components/folder-selector/folder-selector.html` | Vistas `SIN SEÑAL`, `SINTONIZANDO…` y `EN SINTONÍA` |
| `src/app/services/file-system.service.ts` | Wrapper de `showDirectoryPicker`, recorrido recursivo y filtro de extensiones |
| `src/app/services/storage.service.ts` | Persistencia `IndexedDB` (`LocalTVDB`) de handles de directorio |
