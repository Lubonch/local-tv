import {
  Component,
  OnInit,
  OnDestroy,
  ChangeDetectorRef,
  Input,
  HostBinding
} from '@angular/core';
import { CommonModule } from '@angular/common';
import { ClockService } from '../../services/clock.service';
import { WeatherService, WeatherData } from '../../services/weather.service';
import { WeatherIconComponent } from '../weather-icon/weather-icon';
import { Subscription } from 'rxjs';

@Component({
  selector: 'app-overlay',
  imports: [CommonModule, WeatherIconComponent],
  templateUrl: './overlay.html',
  styleUrl: './overlay.css'
})
export class OverlayComponent implements OnInit, OnDestroy {
  @Input() @HostBinding('class.controls-visible') controlsVisible = false;

  currentTime: Date = new Date();
  weatherData: WeatherData | null = null;

  private clockSubscription?: Subscription;
  private weatherSubscription?: Subscription;

  constructor(
    private clockService: ClockService,
    private weatherService: WeatherService,
    private cdr: ChangeDetectorRef
  ) { }

  ngOnInit(): void {
    this.clockService.start();
    this.clockSubscription = this.clockService.currentTime$.subscribe(time => {
      this.currentTime = time;
      this.cdr.markForCheck();
    });

    this.weatherService.startWeatherUpdates();
    this.weatherSubscription = this.weatherService.weatherData$.subscribe(data => {
      this.weatherData = data;
      this.cdr.markForCheck();
    });
  }

  ngOnDestroy(): void {
    this.clockService.stop();
    this.weatherService.stopWeatherUpdates();

    this.clockSubscription?.unsubscribe();
    this.weatherSubscription?.unsubscribe();
  }

  get timeText(): string {
    return this.clockService.formatTime(this.currentTime, false);
  }

  get holidayEmoji(): string | null {
    const day = this.currentTime.getDate();
    const month = this.currentTime.getMonth() + 1;

    if (month === 12 && (day === 24 || day === 25)) {
      return '🎄';
    }

    if ((month === 12 && day === 31) || (month === 1 && day === 1)) {
      return '🎆';
    }

    return null;
  }

  get hasValidWeather(): boolean {
    return (
      !!this.weatherData &&
      !this.weatherData.isFallback &&
      typeof this.weatherData.temperature === 'number' &&
      isFinite(this.weatherData.temperature)
    );
  }

  get hasFallbackTemperature(): boolean {
    return !this.hasValidWeather;
  }

  get temperatureNumber(): string | null {
    if (!this.hasValidWeather || !this.weatherData) {
      return null;
    }
    return this.weatherData.temperature.toFixed(1);
  }

  get temperatureText(): string {
    if (!this.hasValidWeather || !this.weatherData) {
      return '--°';
    }
    if (this.weatherData.temperature === 999) {
      return '🔥 999°';
    }
    return `${this.weatherData.temperature.toFixed(1)}°`;
  }

  get showWeatherIcon(): boolean {
    return (
      this.hasValidWeather &&
      this.weatherData!.temperature !== 999 &&
      this.weatherData!.weatherCode >= 0
    );
  }

  get ariaLabel(): string {
    const temp = this.temperatureNumber;
    const tempLabel = temp
      ? `temperatura ${temp} grados`
      : 'temperatura no disponible';
    return `Hora ${this.timeText}, ${tempLabel}`;
  }

  get tooltipText(): string | null {
    if (!this.hasValidWeather || !this.weatherData || this.weatherData.temperature === 999) {
      return null;
    }

    const parts: string[] = [];
    if (typeof this.weatherData.feelsLike === 'number' && this.weatherData.feelsLike !== 999) {
      parts.push(`Sensación térmica: ${this.weatherData.feelsLike.toFixed(1)}°`);
    }
    if (this.weatherData.location) {
      parts.push(this.weatherData.location);
    }
    return parts.length > 0 ? parts.join(' · ') : null;
  }
}
