import {
  Component,
  OnInit,
  OnDestroy,
  ViewChild,
  ElementRef,
  AfterViewInit,
  ChangeDetectorRef
} from '@angular/core';
import { PlaylistService } from '../../services/playlist.service';
import { VideoFile } from '../../services/file-system.service';
import { StorageService } from '../../services/storage.service';
import { LoggerService } from '../../services/logger.service';
import { CommonModule } from '@angular/common';
import { OverlayComponent } from '../overlay/overlay';
import { VideoProgressBarComponent } from '../video-progress-bar/video-progress-bar';
import { VideoInfoOverlayComponent } from '../video-info-overlay/video-info-overlay';
import { VolumeControlComponent } from '../volume-control/volume-control';
import { ChannelGridComponent, ChannelGridItem, cleanChannelTitle } from '../channel-grid/channel-grid';

@Component({
  selector: 'app-video-player',
  imports: [CommonModule, OverlayComponent, VideoProgressBarComponent, VideoInfoOverlayComponent, VolumeControlComponent, ChannelGridComponent],
  templateUrl: './video-player.html',
  styleUrl: './video-player.css'
})
export class VideoPlayerComponent implements OnInit, OnDestroy, AfterViewInit {
  @ViewChild('videoElement', { static: false }) videoElement!: ElementRef<HTMLVideoElement>;
  @ViewChild('channelGridButton') channelGridButton?: ElementRef<HTMLButtonElement>;

  currentVideo: VideoFile | null = null;
  currentVideoUrl: string = '';
  nextVideo: VideoFile | null = null;
  isLoading: boolean = false;
  error: string | null = null;
  errorCount: number = 0;
  private maxConsecutiveErrors: number = 3;
  showControls: boolean = false;
  private hideControlsTimeout: any;
  private controlsHideDelay: number = 2500;
  private isProgressDragging: boolean = false;
  private hasFocusWithin: boolean = false;
  private pointerDownShowedControls: boolean = false;
  private lastMoveShowTime: number = 0;
  private errorAutoSkipTimeout: any;
  private errorAutoSkipDelay: number = 4000;

  showChannelGrid: boolean = false;
  channelGridItems: ChannelGridItem[] = [];

  bannerName: string = '';
  showChannelBanner: boolean = false;
  private bannerStayTimer: any;
  private bannerRemoveTimer: any;
  private bannerRevealTimer: any;

  currentTime: number = 0;
  duration: number = 0;
  private updateInterval: any;

  volume: number = 100;
  isMuted: boolean = false;
  private readonly VOLUME_STORAGE_KEY = 'video-volume';
  private readonly MUTE_STORAGE_KEY = 'video-muted';

  constructor(
    private playlistService: PlaylistService,
    private storageService: StorageService,
    private logger: LoggerService,
    private cdr: ChangeDetectorRef,
    private elementRef: ElementRef
  ) { }

  ngOnInit(): void {
    this.playlistService.currentVideo$.subscribe(video => {
      this.currentVideo = video;
    });

    this.loadVolume();
    this.loadNextVideo();
  }

  ngAfterViewInit(): void {
  }

  ngOnDestroy(): void {
    if (this.updateInterval) {
      clearInterval(this.updateInterval);
    }
    if (this.hideControlsTimeout) {
      clearTimeout(this.hideControlsTimeout);
    }
    if (this.errorAutoSkipTimeout) {
      clearTimeout(this.errorAutoSkipTimeout);
    }
    this.clearBannerTimers();
  }

  loadNextVideo(): void {
    this.clearErrorAutoSkip();
    this.showChannelGrid = false;
    const nextVideo = this.playlistService.getNextVideo();
    if (nextVideo) {
      if (this.currentVideoUrl) {
        URL.revokeObjectURL(this.currentVideoUrl);
      }

      this.currentVideo = nextVideo;
      this.currentVideoUrl = URL.createObjectURL(nextVideo.file);
      this.error = null;
      this.isLoading = true;
      this.currentTime = 0;
      this.duration = 0;

      // Reset volume to 100% when changing video
      this.onVolumeChange(100);

      this.showChannelBannerFor(nextVideo.name);
      this.preloadNextVideo();
      this.cdr.markForCheck();
    } else {
      if (this.errorCount >= this.maxConsecutiveErrors) {
        this.error = 'Demasiados errores consecutivos. Verificá que los archivos sean videos válidos.';
      } else {
        this.error = 'No hay videos disponibles.';
      }
      this.isLoading = false;
      this.cdr.markForCheck();
    }
  }

  loadPreviousVideo(): void {
    this.clearErrorAutoSkip();
    this.showChannelGrid = false;
    const previousVideo = this.playlistService.getPreviousVideo();
    if (previousVideo) {
      if (this.currentVideoUrl) {
        URL.revokeObjectURL(this.currentVideoUrl);
      }

      this.currentVideo = previousVideo;
      this.currentVideoUrl = URL.createObjectURL(previousVideo.file);
      this.error = null;
      this.isLoading = true;
      this.currentTime = 0;
      this.duration = 0;

      this.showChannelBannerFor(previousVideo.name);
      this.preloadNextVideo();
      this.cdr.markForCheck();
    }
  }

  openChannelGrid(): void {
    if (this.error || this.showChannelGrid) {
      return;
    }
    const playlist = this.playlistService.getPlaylist();
    if (playlist.length === 0) {
      return;
    }
    const currentIndex = this.playlistService.getCurrentIndex();
    this.channelGridItems = playlist.map((video, index) => ({
      index,
      channelNumber: index + 1,
      name: video.name,
      title: cleanChannelTitle(video.name) || video.name,
      isCurrent: index === currentIndex
    }));
    this.showChannelGrid = true;
    this.showControls = true;
    if (this.hideControlsTimeout) {
      clearTimeout(this.hideControlsTimeout);
      this.hideControlsTimeout = null;
    }
    this.hideChannelBanner();
    this.cdr.markForCheck();
  }

  closeChannelGrid(): void {
    this.finishCloseChannelGrid(true);
  }

  onChannelSelected(index: number): void {
    const wasCurrent = index === this.playlistService.getCurrentIndex();
    const selected = wasCurrent
      ? this.currentVideo
      : this.playlistService.selectVideoByIndex(index);
    this.finishCloseChannelGrid(true);
    if (selected && !wasCurrent) {
      this.playSelectedVideo(selected);
    }
  }

  private finishCloseChannelGrid(restoreFocus: boolean): void {
    this.showChannelGrid = false;
    this.cdr.markForCheck();
    if (restoreFocus) {
      setTimeout(() => {
        this.channelGridButton?.nativeElement.focus();
      }, 0);
    }
    this.scheduleHideControls();
  }

  private playSelectedVideo(video: VideoFile): void {
    this.clearErrorAutoSkip();
    if (this.currentVideoUrl) {
      URL.revokeObjectURL(this.currentVideoUrl);
    }

    this.currentVideo = video;
    this.currentVideoUrl = URL.createObjectURL(video.file);
    this.error = null;
    this.isLoading = true;
    this.currentTime = 0;
    this.duration = 0;

    this.showChannelBannerFor(video.name);
    this.preloadNextVideo();
    this.cdr.markForCheck();
  }

  onVideoEnded(): void {
    this.loadNextVideo();
  }

  onVideoError(event: Event): void {
    this.logger.error('Error cargando video:', this.currentVideo?.name);
    this.showChannelGrid = false;
    this.errorCount++;
    this.isLoading = false;
    this.hideControlsNow();
    this.hideChannelBanner();

    if (this.errorCount >= this.maxConsecutiveErrors) {
      this.error = 'Demasiados errores consecutivos. Verificá que los archivos sean videos válidos.';
      this.clearErrorAutoSkip();
    } else {
      this.error = `No se pudo reproducir "${this.currentVideo?.name}". Verificá el formato o códec del archivo.`;
      this.scheduleErrorAutoSkip();
    }
    this.cdr.markForCheck();
  }

  private scheduleErrorAutoSkip(): void {
    this.clearErrorAutoSkip();
    this.errorAutoSkipTimeout = setTimeout(() => {
      this.errorAutoSkipTimeout = null;
      this.loadNextVideo();
    }, this.errorAutoSkipDelay);
  }

  private clearErrorAutoSkip(): void {
    if (this.errorAutoSkipTimeout) {
      clearTimeout(this.errorAutoSkipTimeout);
      this.errorAutoSkipTimeout = null;
    }
  }

  onVideoLoaded(): void {
    this.clearErrorAutoSkip();
    this.isLoading = false;
    this.errorCount = 0;
    this.error = null;

    const video = this.videoElement?.nativeElement;
    if (video) {
      // Verificar si el video tiene dimensiones (problema común con H.265)
      if (video.videoWidth === 0 || video.videoHeight === 0) {
        this.logger.warn('Video cargado pero sin dimensiones - posible problema de codec H.265');
        this.error = `El video "${this.currentVideo?.name}" parece estar codificado en H.265. Convertilo a H.264 para reproducirlo.`;
        this.isLoading = false;
        this.cdr.markForCheck();
        return;
      }

      this.duration = video.duration;
      this.applyVolume();
      this.startTimeUpdate();

      video.play().catch(error => {
        this.logger.error('Error al reproducir video:', error);
      });
    }
    this.cdr.markForCheck();
  }

  private startTimeUpdate(): void {
    if (this.updateInterval) {
      clearInterval(this.updateInterval);
    }

    this.updateInterval = setInterval(() => {
      const video = this.videoElement?.nativeElement;
      if (video && !isNaN(video.currentTime)) {
        this.currentTime = video.currentTime;
        this.duration = video.duration || 0;
        this.cdr.markForCheck();
      }
    }, 100);
  }

  onSeek(time: number): void {
    const video = this.videoElement?.nativeElement;
    if (video && isFinite(time)) {
      video.currentTime = time;
      this.currentTime = time;
    }
  }

  private preloadNextVideo(): void {
    const playlist = this.playlistService.getPlaylist();
    const currentIndex = this.playlistService.getCurrentIndex();

    if (playlist.length > 1 && currentIndex < playlist.length - 1) {
      this.nextVideo = playlist[currentIndex + 1];
    }
  }

  togglePlayPause(): void {
    const video = this.videoElement?.nativeElement;
    if (video) {
      if (video.paused) {
        video.play();
      } else {
        video.pause();
      }
    }
  }

  enterFullscreen(): void {
    const videoContainer = this.videoElement?.nativeElement.parentElement;
    if (videoContainer) {
      if (videoContainer.requestFullscreen) {
        videoContainer.requestFullscreen().catch(err => {
          console.error('No se pudo entrar en pantalla completa:', err);
        });
      }
    }
  }

  onKeyPress(event: KeyboardEvent): void {
    if (this.showChannelGrid) {
      if (event.key === 'Escape') {
        event.preventDefault();
        this.closeChannelGrid();
      }
      return;
    }

    const video = this.videoElement?.nativeElement;
    if (!video) return;

    const target = event.target as HTMLElement | null;
    if (
      target &&
      target.closest('input, textarea, select, .city-selector, app-overlay .city-panel')
    ) {
      return;
    }

    this.clearErrorAutoSkip();

    if (event.shiftKey && (event.key === 'ArrowRight' || event.key === 'ArrowLeft')) {
      event.preventDefault();
      this.hideControlsNow();
      this.hideChannelBanner();
      if (event.key === 'ArrowRight') {
        this.loadNextVideo();
      } else {
        this.loadPreviousVideo();
      }
      return;
    }

    this.showControlsTemporarily();

    switch(event.key) {
      case ' ':
        event.preventDefault();
        this.togglePlayPause();
        break;
      case 'ArrowRight':
        event.preventDefault();
        this.seek(5);
        break;
      case 'ArrowLeft':
        event.preventDefault();
        this.seek(-5);
        break;
      case 'ArrowUp':
        event.preventDefault();
        this.adjustVolume(5);
        break;
      case 'ArrowDown':
        event.preventDefault();
        this.adjustVolume(-5);
        break;
      case 'm':
      case 'M':
        event.preventDefault();
        this.onMuteToggle();
        break;
      case 'j':
      case 'J':
        event.preventDefault();
        this.seek(-10);
        break;
      case 'l':
      case 'L':
        event.preventDefault();
        this.seek(10);
        break;
      case '0':
      case '1':
      case '2':
      case '3':
      case '4':
      case '5':
      case '6':
      case '7':
      case '8':
      case '9':
        event.preventDefault();
        const percentage = parseInt(event.key) * 10;
        this.seekToPercentage(percentage);
        break;
      case 'f':
      case 'F':
        event.preventDefault();
        this.enterFullscreen();
        break;
    }
  }

  private seek(seconds: number): void {
    const video = this.videoElement?.nativeElement;
    if (video && this.duration > 0) {
      const newTime = Math.max(0, Math.min(video.currentTime + seconds, this.duration));
      video.currentTime = newTime;
    }
  }

  private seekToPercentage(percentage: number): void {
    const video = this.videoElement?.nativeElement;
    if (video && this.duration > 0) {
      const newTime = (this.duration * percentage) / 100;
      video.currentTime = newTime;
    }
  }

  private isInteractiveTarget(target: HTMLElement | null): boolean {
    return !!target && !!target.closest(
      'button, input, select, textarea, a[href], [role="slider"], app-volume-control, app-video-progress-bar, app-channel-grid, .progress-container, .progress-bar, .signal-actions, app-overlay .city-selector'
    );
  }

  onMouseMove(): void {
    if (this.error || this.showChannelGrid) return;
    if (!this.showControls) {
      this.lastMoveShowTime = Date.now();
    }
    this.showControlsTemporarily();
  }

  onMouseEnter(): void {
    if (this.showChannelGrid) return;
    this.showControlsTemporarily();
  }

  onMouseLeave(): void {
    if (this.showChannelGrid) return;
    this.scheduleHideControls();
  }

  onContainerPointerDown(event: PointerEvent): void {
    if (this.error || this.showChannelGrid) return;
    const target = event.target as HTMLElement | null;
    if (this.isInteractiveTarget(target)) {
      return;
    }
    const shownByRecentMove =
      this.lastMoveShowTime > 0 && Date.now() - this.lastMoveShowTime < 500;
    this.pointerDownShowedControls = !this.showControls || shownByRecentMove;
    if (!this.showControls) {
      this.showControlsTemporarily();
    } else if (!shownByRecentMove) {
      this.scheduleHideControls();
    }
  }

  onContainerClick(event: MouseEvent): void {
    if (this.error || this.showChannelGrid) return;
    const target = event.target as HTMLElement | null;
    if (this.isInteractiveTarget(target)) {
      return;
    }

    const shownByRecentMove =
      this.lastMoveShowTime > 0 && Date.now() - this.lastMoveShowTime < 500;
    const shouldShow =
      this.pointerDownShowedControls || shownByRecentMove || !this.showControls;
    this.pointerDownShowedControls = false;
    this.lastMoveShowTime = 0;

    if (shouldShow) {
      this.showControlsTemporarily();
    } else {
      this.hideControlsNow();
    }
    this.clearErrorAutoSkip();
    this.hideChannelBanner();
  }

  private isRealControlFocus(target: EventTarget | null): boolean {
    const container = this.elementRef.nativeElement as HTMLElement;
    if (!(target instanceof HTMLElement) || target === container) {
      return false;
    }
    if (!container.contains(target)) {
      return false;
    }
    if (!target.matches('button, input, select, textarea, a[href], [role="slider"]')) {
      return false;
    }
    // Mouse clicks focus buttons too; only pause auto-hide for keyboard focus
    // so controls still hide after pointer interaction.
    return target.matches(':focus-visible');
  }

  onFocusIn(event: FocusEvent): void {
    if (this.error) {
      this.hasFocusWithin = this.isRealControlFocus(event.target);
      return;
    }
    this.hasFocusWithin = this.isRealControlFocus(event.target);
    this.showControls = true;
    if (this.hideControlsTimeout) {
      clearTimeout(this.hideControlsTimeout);
      this.hideControlsTimeout = null;
    }
    if (!this.hasFocusWithin) {
      this.scheduleHideControls();
    }
    this.hideChannelBanner();
    this.cdr.markForCheck();
  }

  onFocusOut(): void {
    setTimeout(() => {
      const active = document.activeElement;
      this.hasFocusWithin = this.isRealControlFocus(active);
      if (!this.hasFocusWithin) {
        this.scheduleHideControls();
      }
    }, 0);
  }

  onProgressDragging(dragging: boolean): void {
    this.isProgressDragging = dragging;
    if (dragging) {
      if (this.hideControlsTimeout) {
        clearTimeout(this.hideControlsTimeout);
        this.hideControlsTimeout = null;
      }
      this.showControls = true;
    } else {
      this.scheduleHideControls();
    }
    this.cdr.markForCheck();
  }

  private showControlsTemporarily(): void {
    if (this.error) return;
    this.showControls = true;
    this.scheduleHideControls();
    this.hideChannelBanner();
    this.cdr.markForCheck();
  }

  private scheduleHideControls(): void {
    if (this.hideControlsTimeout) {
      clearTimeout(this.hideControlsTimeout);
      this.hideControlsTimeout = null;
    }
    if (this.isProgressDragging || this.hasFocusWithin || this.showChannelGrid) {
      return;
    }
    this.hideControlsTimeout = setTimeout(() => {
      this.hideControlsTimeout = null;
      if (this.showChannelGrid) {
        return;
      }
      this.showControls = false;
      this.cdr.markForCheck();
    }, this.controlsHideDelay);
  }

  private hideControlsNow(): void {
    if (this.hideControlsTimeout) {
      clearTimeout(this.hideControlsTimeout);
      this.hideControlsTimeout = null;
    }
    if (this.showChannelGrid) {
      return;
    }
    this.showControls = false;
    this.cdr.markForCheck();
  }

  private showChannelBannerFor(name: string): void {
    this.clearBannerTimers();

    if (this.showControls) {
      this.bannerName = '';
      this.showChannelBanner = false;
      return;
    }

    this.bannerName = name;
    this.showChannelBanner = false;
    this.cdr.markForCheck();

    this.bannerRevealTimer = setTimeout(() => {
      this.showChannelBanner = true;
      this.cdr.markForCheck();
    }, 16);

    this.bannerStayTimer = setTimeout(() => {
      this.hideChannelBanner();
    }, 2500 + 16);
  }

  private hideChannelBanner(): void {
    if (this.bannerStayTimer) {
      clearTimeout(this.bannerStayTimer);
      this.bannerStayTimer = null;
    }
    if (this.bannerRevealTimer) {
      clearTimeout(this.bannerRevealTimer);
      this.bannerRevealTimer = null;
    }
    if (this.bannerRemoveTimer) {
      clearTimeout(this.bannerRemoveTimer);
      this.bannerRemoveTimer = null;
    }

    if (!this.showChannelBanner && !this.bannerName) {
      return;
    }

    this.showChannelBanner = false;
    this.cdr.markForCheck();

    this.bannerRemoveTimer = setTimeout(() => {
      this.bannerName = '';
      this.bannerRemoveTimer = null;
      this.cdr.markForCheck();
    }, 300);
  }

  private clearBannerTimers(): void {
    if (this.bannerStayTimer) {
      clearTimeout(this.bannerStayTimer);
      this.bannerStayTimer = null;
    }
    if (this.bannerRemoveTimer) {
      clearTimeout(this.bannerRemoveTimer);
      this.bannerRemoveTimer = null;
    }
    if (this.bannerRevealTimer) {
      clearTimeout(this.bannerRevealTimer);
      this.bannerRevealTimer = null;
    }
  }

  onChangeFolder(): void {
    this.clearErrorAutoSkip();
    if (this.currentVideoUrl) {
      URL.revokeObjectURL(this.currentVideoUrl);
    }
    window.location.reload();
  }

  onVolumeChange(newVolume: number): void {
    this.volume = newVolume;
    this.isMuted = newVolume === 0;
    this.applyVolume();
    this.saveVolume();
    this.cdr.markForCheck();
  }

  onMuteToggle(): void {
    this.isMuted = !this.isMuted;
    this.applyVolume();
    localStorage.setItem(this.MUTE_STORAGE_KEY, JSON.stringify(this.isMuted));
    this.cdr.markForCheck();
  }

  private loadVolume(): void {
    const savedVolume = localStorage.getItem(this.VOLUME_STORAGE_KEY);
    const savedMute = localStorage.getItem(this.MUTE_STORAGE_KEY);

    if (savedVolume) {
      this.volume = parseInt(savedVolume);
    }

    if (savedMute) {
      this.isMuted = JSON.parse(savedMute);
    }
  }

  private saveVolume(): void {
    localStorage.setItem(this.VOLUME_STORAGE_KEY, this.volume.toString());
  }

  private applyVolume(): void {
    const video = this.videoElement?.nativeElement;
    if (video) {
      video.volume = this.isMuted ? 0 : this.volume / 100;
    }
  }

  private adjustVolume(delta: number): void {
    const newVolume = Math.max(0, Math.min(400, this.volume + delta));
    this.onVolumeChange(newVolume);
  }
}
