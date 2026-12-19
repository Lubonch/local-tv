import { Injectable } from '@angular/core';

export interface VideoFile {
  file: File;
  name: string;
  path: string;
  url?: string;
  folderIndex?: number; // Para identificar de qué carpeta viene
}

interface ScannedVideoEntry {
  handle: FileSystemFileHandle;
  name: string;
  path: string;
  folderIndex: number;
}

@Injectable({
  providedIn: 'root'
})
export class FileSystemService {
  private directoryHandles: (FileSystemDirectoryHandle | null)[] = [null, null];
  private readonly VIDEO_EXTENSIONS = [
    '.mp4', '.mkv', '.webm', '.avi', '.mov',
    '.m4v', '.wmv', '.flv', '.ogv', '.3gp'
  ];

  constructor() { }

  async selectFolder(folderIndex: number = 0): Promise<FileSystemDirectoryHandle | null> {
    try {
      if (!('showDirectoryPicker' in window)) {
        throw new Error('File System Access API no está soportada en este navegador');
      }

      this.directoryHandles[folderIndex] = await (window as any).showDirectoryPicker({
        mode: 'read'
      });

      return this.directoryHandles[folderIndex];
    } catch (error) {
      console.error('Error seleccionando carpeta:', error);
      return null;
    }
  }

  async scanForVideos(
    folderIndices: number[] = [0, 1],
    progressCallback?: (current: number, total: number) => void
  ): Promise<VideoFile[]> {
    const entries: ScannedVideoEntry[] = [];

    for (const folderIndex of folderIndices) {
      const handle = this.directoryHandles[folderIndex];
      if (handle) {
        try {
          await this.collectVideoEntries(handle, '', entries, folderIndex);
        } catch (error) {
          console.warn(`Error escaneando carpeta ${folderIndex + 1}:`, error);
          // Continuar con la siguiente carpeta
        }
      }
    }

    if (entries.length === 0) {
      throw new Error('No hay carpetas seleccionadas o no se encontraron videos');
    }

    const videos: VideoFile[] = [];
    for (let i = 0; i < entries.length; i++) {
      const entry = entries[i];
      try {
        const file = await entry.handle.getFile();
        videos.push({
          file: file,
          name: entry.name,
          path: entry.path,
          folderIndex: entry.folderIndex
        });
      } catch (fileError: any) {
        console.warn(`No se pudo acceder al archivo "${entry.path}":`, fileError.message);
        // Continuar con el siguiente archivo - no bloquear todo el escaneo
      }

      if (progressCallback) {
        progressCallback(i + 1, entries.length);
      }
    }

    return videos;
  }

  private async collectVideoEntries(
    dirHandle: FileSystemDirectoryHandle,
    currentPath: string,
    entries: ScannedVideoEntry[],
    folderIndex: number
  ): Promise<void> {
    try {
      for await (const entry of dirHandle.values()) {
        const path = currentPath ? `${currentPath}/${entry.name}` : entry.name;

        if (entry.kind === 'file') {
          if (this.isVideoFile(entry.name)) {
            entries.push({
              handle: entry as FileSystemFileHandle,
              name: entry.name,
              path: path,
              folderIndex: folderIndex
            });
          }
        } else if (entry.kind === 'directory') {
          try {
            const subDirHandle = entry as FileSystemDirectoryHandle;
            await this.collectVideoEntries(subDirHandle, path, entries, folderIndex);
          } catch (dirError: any) {
            console.warn(`No se pudo acceder al directorio "${path}":`, dirError.message);
            // Continuar con el siguiente directorio
          }
        }
      }
    } catch (error: any) {
      console.error('Error escaneando directorio:', error);
      // No relanzar el error para no detener todo el proceso
    }
  }

  private isVideoFile(filename: string): boolean {
    const lowerFilename = filename.toLowerCase();
    return this.VIDEO_EXTENSIONS.some(ext => lowerFilename.endsWith(ext));
  }

  getDirectoryHandle(folderIndex: number = 0): FileSystemDirectoryHandle | null {
    return this.directoryHandles[folderIndex] || null;
  }

  setDirectoryHandle(handle: FileSystemDirectoryHandle, folderIndex: number = 0): void {
    this.directoryHandles[folderIndex] = handle;
  }

  getAllDirectoryHandles(): (FileSystemDirectoryHandle | null)[] {
    return [...this.directoryHandles];
  }

  hasAnyDirectory(): boolean {
    return this.directoryHandles.some(handle => handle !== null);
  }

  clearDirectoryHandle(folderIndex: number = 0): void {
    this.directoryHandles[folderIndex] = null;
  }

  clearAllDirectoryHandles(): void {
    this.directoryHandles = [null, null];
  }

  isSupported(): boolean {
    return 'showDirectoryPicker' in window;
  }

  revokeVideoUrls(videos: VideoFile[]): void {
    videos.forEach(video => {
      if (video.url) {
        URL.revokeObjectURL(video.url);
      }
    });
  }
}
