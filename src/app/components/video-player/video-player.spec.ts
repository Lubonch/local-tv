import { VideoPlayerComponent } from './video-player';
import { PlaylistService } from '../../services/playlist.service';
import { VideoFile } from '../../services/file-system.service';

function makeVideo(name: string): VideoFile {
  return {
    file: new File(['video'], name, { type: 'video/mp4' }),
    name,
    path: name
  };
}

function createComponent(playlist: PlaylistService): VideoPlayerComponent {
  const logger = { log() {}, debug() {}, warn() {}, error() {} };
  const cdr = { markForCheck() {} };
  const elementRef = { nativeElement: document.createElement('div') };
  return new VideoPlayerComponent(
    playlist,
    {} as any,
    logger as any,
    cdr as any,
    elementRef as any
  );
}

describe('VideoPlayerComponent channel grid integration', () => {
  let playlist: PlaylistService;

  beforeEach(() => {
    jasmine.clock().install();
    playlist = new PlaylistService();
  });

  afterEach(() => {
    jasmine.clock().uninstall();
  });

  it('builds channel items and keeps controls visible while the grid is open', () => {
    playlist.loadPlaylist([makeVideo('uno.mp4'), makeVideo('dos.mp4'), makeVideo('tres.mp4')]);
    playlist.selectVideoByIndex(0);

    const component = createComponent(playlist);
    component.currentVideo = playlist.getCurrentVideo();
    component.showControls = true;

    component.openChannelGrid();
    expect(component.showChannelGrid).toBeTrue();
    expect(component.channelGridItems.length).toBe(3);
    expect(component.channelGridItems.find(item => item.isCurrent)?.index).toBe(0);
    expect(component.channelGridItems[0].channelNumber).toBe(1);
    expect(component.channelGridItems[0].title).toBe(playlist.getPlaylist()[0].name.replace(/\.mp4$/, ''));

    (component as any).scheduleHideControls();
    jasmine.clock().tick(3000);
    expect(component.showControls).toBeTrue();
    expect(component.showChannelGrid).toBeTrue();

    component.closeChannelGrid();
    expect(component.showChannelGrid).toBeFalse();
    jasmine.clock().tick(3000);
    expect(component.showControls).toBeFalse();
  });

  it('selects another channel, closes the grid and keeps playlist state in sync', () => {
    spyOn(URL, 'createObjectURL').and.returnValue('blob:selected');
    spyOn(URL, 'revokeObjectURL');

    playlist.loadPlaylist([makeVideo('uno.mp4'), makeVideo('dos.mp4'), makeVideo('tres.mp4')]);
    playlist.selectVideoByIndex(0);

    const component = createComponent(playlist);
    component.error = null;
    component.showControls = true;
    component.currentVideo = playlist.getCurrentVideo();
    component.currentVideoUrl = 'blob:current';

    const target = playlist.getPlaylist()[2];
    component.openChannelGrid();
    component.onChannelSelected(2);

    expect(component.showChannelGrid).toBeFalse();
    expect(playlist.getCurrentIndex()).toBe(2);
    expect(component.currentVideo?.name).toBe(target.name);
    expect(component.currentVideoUrl).toBe('blob:selected');
    jasmine.clock().tick(0);
  });

  it('does not reload when the current channel is selected', () => {
    const createObjectUrlSpy = spyOn(URL, 'createObjectURL').and.returnValue('blob:new');
    playlist.loadPlaylist([makeVideo('uno.mp4'), makeVideo('dos.mp4')]);
    playlist.selectVideoByIndex(0);

    const component = createComponent(playlist);
    component.error = null;
    component.showControls = true;
    component.currentVideo = playlist.getCurrentVideo();
    component.currentVideoUrl = 'blob:current';

    component.openChannelGrid();
    component.onChannelSelected(0);

    expect(component.showChannelGrid).toBeFalse();
    expect(createObjectUrlSpy).not.toHaveBeenCalled();
    expect(component.currentVideoUrl).toBe('blob:current');
    jasmine.clock().tick(0);
  });

  it('ignores player shortcuts while the grid is open and closes on Escape', () => {
    playlist.loadPlaylist([makeVideo('uno.mp4'), makeVideo('dos.mp4')]);
    playlist.selectVideoByIndex(0);

    const component = createComponent(playlist);
    const fakeVideo = { currentTime: 30, duration: 100, paused: false };
    (component as any).videoElement = { nativeElement: fakeVideo };
    component.showControls = true;
    component.openChannelGrid();

    const seekEvent = new KeyboardEvent('keydown', { key: 'ArrowRight', cancelable: true });
    component.onKeyPress(seekEvent);
    expect(fakeVideo.currentTime).toBe(30);
    expect(seekEvent.defaultPrevented).toBeFalse();

    const escape = new KeyboardEvent('keydown', { key: 'Escape', cancelable: true });
    component.onKeyPress(escape);
    expect(escape.defaultPrevented).toBeTrue();
    expect(component.showChannelGrid).toBeFalse();
    jasmine.clock().tick(0);
  });
});
