LOCAL TV - CANALES (PortMaster)
===============================

1. CANALES LOCALES (por carpeta)
--------------------------------
Creá una subcarpeta por cada canal dentro de este directorio (`localtv/channels/`):

  channels/
  ├── 01 - Dibujos/
  │   ├── logo.png            (opcional: logo del canal en el HUD)
  │   ├── episodio_01.mp4
  │   └── episodio_02.mkv
  ├── 02 - Peliculas/
  │   ├── logo.png
  │   └── clasico.mp4
  └── 03 - Musica/
      └── recital.webm

Cada subcarpeta se muestra como un canal independiente (nombre de carpeta = nombre
del canal) y reproduce sus videos de forma continua y aleatoria.

Formatos de video compatibles:
.mp4, .mkv, .webm, .avi, .mov, .m4v, .flv, .ts, .ogv, .3gp, .wmv

2. LISTAS DE STREAMING (.m3u / .m3u8)
-------------------------------------
Copiá archivos `.m3u` o `.m3u8` directamente aquí (`localtv/channels/`) o dentro de
`localtv/channels/playlists/`.

Cada entrada de stream se integra automáticamente en la misma grilla y flujo de zapping.

3. LOGOS LOCALES PARA CANALES M3U (sin descargas remotas)
---------------------------------------------------------
Local TV PortMaster utiliza únicamente logos locales:
- Para canales de carpeta: colocá `logo.png` dentro de la carpeta del canal.
- Para canales M3U: podés colocar un PNG en `channels/logos/<Nombre del Canal>.png`
  o indicar una ruta local en el atributo `tvg-logo`. Las URLs HTTP/HTTPS en `tvg-logo`
  se ignoran para mantener el arranque rápido y sin descargas de imágenes.

4. CONTROLES PRINCIPALES
------------------------
- L1 / R1 (o PgUp / PgDn): Zapping de canal (CH- / CH+)
- D-Pad Arriba / Abajo: Navegar grilla de canales (pantalla inferior o OSD)
- A / Enter: Sintonizar canal seleccionado
- Y / Select / G: Abrir o cerrar grilla OSD (en dispositivos de pantalla única)
- L2 / R2 (o Izq / Der): Video anterior / siguiente dentro del canal local
- X / Espacio: Pausar / Reanudar
- Vol+ / Vol- (o + / -): Volumen
- SELECT + START (o Esc): Salir a PortMaster
