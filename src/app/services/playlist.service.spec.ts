import { PlaylistService } from './playlist.service';
import { VideoFile } from './file-system.service';

function makeVideo(name: string): VideoFile {
  return {
    file: new File(['video'], name, { type: 'video/mp4' }),
    name,
    path: name
  };
}

describe('PlaylistService', () => {
  let service: PlaylistService;

  beforeEach(() => {
    service = new PlaylistService();
  });

  it('selects a specific video by index and emits it', () => {
    service.loadPlaylist([makeVideo('uno.mp4'), makeVideo('dos.mp4'), makeVideo('tres.mp4')]);
    const playlist = service.getPlaylist();
    const partialIndex = playlist.findIndex(video => video.name === 'dos.mp4');

    const emitted: string[] = [];
    service.currentVideo$.subscribe(video => {
      if (video) {
        emitted.push(video.name);
      }
    });

    const selected = service.selectVideoByIndex(partialIndex);

    expect(selected?.name).toBe('dos.mp4');
    expect(service.getCurrentIndex()).toBe(partialIndex);
    expect(service.getCurrentVideo()?.name).toBe('dos.mp4');
    expect(emitted[emitted.length - 1]).toBe('dos.mp4');
  });

  it('returns null for out of range indexes without changing state', () => {
    service.loadPlaylist([makeVideo('uno.mp4'), makeVideo('dos.mp4')]);
    service.selectVideoByIndex(0);

    expect(service.selectVideoByIndex(-1)).toBeNull();
    expect(service.selectVideoByIndex(99)).toBeNull();
    expect(service.getCurrentIndex()).toBe(0);
  });

  it('keeps history and random playback working after manual selection', () => {
    service.loadPlaylist([
      makeVideo('uno.mp4'),
      makeVideo('dos.mp4'),
      makeVideo('tres.mp4')
    ]);
    const playlist = service.getPlaylist();
    const indexOf = (name: string) => playlist.findIndex(video => video.name === name);

    service.selectVideoByIndex(indexOf('uno.mp4'));
    service.selectVideoByIndex(indexOf('dos.mp4'));
    expect(service.getPreviousVideo()?.name).toBe('uno.mp4');
    expect(service.getPreviousVideo()).toBeNull();

    service.selectVideoByIndex(indexOf('dos.mp4'));
    service.selectVideoByIndex(indexOf('tres.mp4'));
    const next = service.getNextVideo();
    expect(next).not.toBeNull();
    expect(['uno.mp4', 'dos.mp4', 'tres.mp4']).toContain(next!.name);
  });

  it('moves a re-selected video to the end of history without duplicates', () => {
    service.loadPlaylist([
      makeVideo('uno.mp4'),
      makeVideo('dos.mp4'),
      makeVideo('tres.mp4')
    ]);
    const playlist = service.getPlaylist();
    const indexOf = (name: string) => playlist.findIndex(video => video.name === name);

    service.selectVideoByIndex(indexOf('uno.mp4'));
    service.selectVideoByIndex(indexOf('dos.mp4'));
    service.selectVideoByIndex(indexOf('tres.mp4'));
    service.selectVideoByIndex(indexOf('uno.mp4'));

    expect(service.getPlayedCount()).toBe(3);
    expect(service.getPreviousVideo()?.name).toBe('tres.mp4');
    expect(service.getPreviousVideo()?.name).toBe('dos.mp4');
  });
});
