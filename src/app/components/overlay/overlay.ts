import {
  Component,
  OnInit,
  OnDestroy,
  ChangeDetectorRef,
  Input,
  HostBinding,
  ViewChild,
  ElementRef
} from '@angular/core';
import { CommonModule } from '@angular/common';
import { ClockService } from '../../services/clock.service';
import { WeatherService, WeatherData, CityOption, WeatherIssue } from '../../services/weather.service';
import { WeatherIconComponent } from '../weather-icon/weather-icon';
import { Subscription, distinctUntilChanged } from 'rxjs';

@Component({
  selector: 'app-overlay',
  imports: [CommonModule, WeatherIconComponent],
  templateUrl: './overlay.html',
  styleUrl: './overlay.css'
})
export class OverlayComponent implements OnInit, OnDestroy {
  @Input() @HostBinding('class.controls-visible') controlsVisible = false;

  @ViewChild('cityInput') cityInput?: ElementRef<HTMLInputElement>;
  @ViewChild('cityTrigger') cityTrigger?: ElementRef<HTMLButtonElement>;

  currentTime: Date = new Date();
  weatherData: WeatherData | null = null;
  weatherUnavailable = false;
  weatherIssue: WeatherIssue | null = null;
  manualCity: CityOption | null = null;

  citySelectorOpen = false;
  citySearchQuery = '';
  cityResults: CityOption[] = [];
  citySearching = false;
  cityQuerySearched = false;
  citySearchError: string | null = null;
  highlightedIndex = -1;

  private clockSubscription?: Subscription;
  private weatherSubscription?: Subscription;
  private weatherUnavailableSubscription?: Subscription;
  private weatherIssueSubscription?: Subscription;
  private manualCitySubscription?: Subscription;
  private searchDebounce?: any;
  private searchSeq = 0;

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

    this.weatherSubscription = this.weatherService.weatherData$.subscribe(data => {
      this.weatherData = data;
      this.cdr.markForCheck();
    });

    this.weatherIssueSubscription = this.weatherService.weatherIssue$.subscribe(issue => {
      this.weatherIssue = issue;
      this.cdr.markForCheck();
    });

    this.manualCitySubscription = this.weatherService.manualCity$.subscribe(city => {
      this.manualCity = city;
      this.cdr.markForCheck();
    });

    this.weatherUnavailableSubscription = this.weatherService.weatherUnavailable$
      .pipe(distinctUntilChanged())
      .subscribe(unavailable => {
        this.weatherUnavailable = unavailable;
        if (unavailable) {
          this.openCitySelector();
        } else {
          this.citySelectorOpen = false;
        }
        this.cdr.markForCheck();
      });

    void this.weatherService.startWeatherUpdates();
  }

  ngOnDestroy(): void {
    this.clockService.stop();
    this.weatherService.stopWeatherUpdates();

    if (this.searchDebounce) {
      clearTimeout(this.searchDebounce);
      this.searchDebounce = null;
    }

    this.clockSubscription?.unsubscribe();
    this.weatherSubscription?.unsubscribe();
    this.weatherUnavailableSubscription?.unsubscribe();
    this.weatherIssueSubscription?.unsubscribe();
    this.manualCitySubscription?.unsubscribe();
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
      isFinite(this.weatherData.temperature) &&
      this.weatherData.temperature !== 999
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
    return `${this.weatherData.temperature.toFixed(1)}°`;
  }

  get showWeatherIcon(): boolean {
    return this.hasValidWeather && this.weatherData!.weatherCode >= 0;
  }

  get ariaLabel(): string {
    const temp = this.temperatureNumber;
    const tempLabel = temp
      ? `temperatura ${temp} grados`
      : 'temperatura no disponible';
    return `Hora ${this.timeText}, ${tempLabel}`;
  }

  get tooltipText(): string | null {
    if (!this.hasValidWeather || !this.weatherData) {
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

  get showCityControl(): boolean {
    return this.weatherUnavailable || !!this.manualCity;
  }

  get manualCityLabel(): string {
    return this.manualCity ? this.weatherService.formatCityLabel(this.manualCity) : '';
  }

  cityDetail(city: CityOption): string {
    const parts: string[] = [];
    const name = city.name.toLowerCase();
    if (city.admin1 && city.admin1.toLowerCase() !== name) {
      parts.push(city.admin1);
    }
    if (city.country && city.country.toLowerCase() !== name) {
      parts.push(city.country);
    }
    return parts.join(', ');
  }

  openCitySelector(): void {
    this.citySelectorOpen = true;
    this.cdr.markForCheck();
    this.focusAfterRender('input');
  }

  closeCitySelector(): void {
    this.citySelectorOpen = false;
    this.cdr.markForCheck();
    this.focusAfterRender('trigger');
  }

  private focusAfterRender(target: 'trigger' | 'input'): void {
    setTimeout(() => {
      if (target === 'input') {
        const input = this.cityInput?.nativeElement;
        if (input) {
          input.focus();
          return;
        }
      }

      const trigger = this.cityTrigger?.nativeElement;
      if (trigger) {
        trigger.focus();
        return;
      }

      document.querySelector<HTMLElement>('.video-container')?.focus();
    }, 0);
  }

  onSelectorKeydown(event: KeyboardEvent): void {
    event.stopPropagation();
    if (event.key === 'Escape') {
      this.closeCitySelector();
    }
  }

  onCityQueryInput(event: Event): void {
    const value = (event.target as HTMLInputElement).value;
    this.citySearchQuery = value;
    this.highlightedIndex = -1;
    this.citySearchError = null;
    this.cityQuerySearched = false;
    this.citySearching = false;
    this.cityResults = [];

    if (this.searchDebounce) {
      clearTimeout(this.searchDebounce);
      this.searchDebounce = null;
    }

    const seq = ++this.searchSeq;
    const query = value.trim();
    if (!query) {
      this.cdr.markForCheck();
      return;
    }

    this.citySearching = true;
    this.searchDebounce = setTimeout(() => {
      this.searchDebounce = null;
      void this.performCitySearch(query, seq);
    }, 300);
    this.cdr.markForCheck();
  }

  private async performCitySearch(query: string, seq: number): Promise<void> {
    if (seq !== this.searchSeq) return;
    this.citySearching = true;
    this.citySearchError = null;
    this.cdr.markForCheck();

    try {
      const results = await this.weatherService.searchCities(query);
      if (seq !== this.searchSeq) return;
      this.cityResults = results;
      this.highlightedIndex = results.length > 0 ? 0 : -1;
      this.cityQuerySearched = true;
    } catch (error) {
      if (seq !== this.searchSeq) return;
      this.cityResults = [];
      this.highlightedIndex = -1;
      this.cityQuerySearched = true;
      this.citySearchError = 'No se pudo buscar la ciudad. Probá de nuevo.';
    } finally {
      if (seq === this.searchSeq) {
        this.citySearching = false;
        this.cdr.markForCheck();
      }
    }
  }

  onCityInputKeydown(event: KeyboardEvent): void {
    event.stopPropagation();

    switch (event.key) {
      case 'ArrowDown':
        if (this.cityResults.length > 0) {
          event.preventDefault();
          this.highlightedIndex = (this.highlightedIndex + 1) % this.cityResults.length;
          this.cdr.markForCheck();
        }
        break;
      case 'ArrowUp':
        if (this.cityResults.length > 0) {
          event.preventDefault();
          this.highlightedIndex =
            (this.highlightedIndex - 1 + this.cityResults.length) % this.cityResults.length;
          this.cdr.markForCheck();
        }
        break;
      case 'Enter': {
        const city =
          this.cityResults[this.highlightedIndex] ?? this.cityResults[0];
        if (city) {
          event.preventDefault();
          this.selectCity(city);
        }
        break;
      }
      case 'Escape':
        this.closeCitySelector();
        break;
    }
  }

  selectCity(city: CityOption): void {
    this.resetSearchState();
    this.citySelectorOpen = false;
    this.cdr.markForCheck();
    void this.weatherService.applyManualCity(city);
    this.focusAfterRender('trigger');
  }

  clearCity(): void {
    this.resetSearchState();
    this.cdr.markForCheck();
    void this.weatherService.clearManualCity();
    this.focusAfterRender('input');
  }

  private resetSearchState(): void {
    if (this.searchDebounce) {
      clearTimeout(this.searchDebounce);
      this.searchDebounce = null;
    }
    this.searchSeq++;
    this.citySearchQuery = '';
    this.cityResults = [];
    this.citySearching = false;
    this.cityQuerySearched = false;
    this.citySearchError = null;
    this.highlightedIndex = -1;
  }
}
