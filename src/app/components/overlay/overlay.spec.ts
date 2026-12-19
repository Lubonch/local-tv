import { provideZonelessChangeDetection } from '@angular/core';
import { ComponentFixture, TestBed } from '@angular/core/testing';
import { BehaviorSubject } from 'rxjs';
import { OverlayComponent } from './overlay';
import { ClockService } from '../../services/clock.service';
import { WeatherService, WeatherData, WeatherIssue, CityOption } from '../../services/weather.service';

class WeatherServiceStub {
  weatherData$ = new BehaviorSubject<WeatherData | null>(null);
  weatherUnavailable$ = new BehaviorSubject<boolean>(false);
  weatherIssue$ = new BehaviorSubject<WeatherIssue | null>(null);
  manualCity$ = new BehaviorSubject<CityOption | null>(null);

  startWeatherUpdates = jasmine.createSpy('startWeatherUpdates').and.resolveTo();
  stopWeatherUpdates = jasmine.createSpy('stopWeatherUpdates');
  searchCities = jasmine.createSpy('searchCities').and.resolveTo([] as CityOption[]);
  applyManualCity = jasmine.createSpy('applyManualCity').and.resolveTo();
  clearManualCity = jasmine.createSpy('clearManualCity').and.resolveTo();

  formatCityLabel(city: CityOption): string {
    const name = city.name.toLowerCase();
    if (city.admin1 && city.admin1.toLowerCase() !== name) {
      return `${city.name}, ${city.admin1}`;
    }
    if (city.country && city.country.toLowerCase() !== name) {
      return `${city.name}, ${city.country}`;
    }
    return city.name;
  }
}

class ClockServiceStub {
  currentTime$ = new BehaviorSubject<Date>(new Date(2026, 11, 19, 10, 30));
  start = jasmine.createSpy('start');
  stop = jasmine.createSpy('stop');

  formatTime(): string {
    return '10:30';
  }
}

function fallbackWeather(): WeatherData {
  return {
    temperature: 999,
    feelsLike: 999,
    description: 'Servicio temporalmente no disponible',
    location: 'Tu ubicación',
    weatherCode: -1,
    isFallback: true
  };
}

describe('OverlayComponent selector de ciudad', () => {
  let fixture: ComponentFixture<OverlayComponent>;
  let root: HTMLElement;
  let weather: WeatherServiceStub;

  beforeEach(async () => {
    weather = new WeatherServiceStub();

    await TestBed.configureTestingModule({
      imports: [OverlayComponent],
      providers: [
        provideZonelessChangeDetection(),
        { provide: ClockService, useValue: new ClockServiceStub() },
        { provide: WeatherService, useValue: weather }
      ]
    }).compileComponents();
  });

  function render(): void {
    fixture = TestBed.createComponent(OverlayComponent);
    fixture.detectChanges();
    root = fixture.nativeElement as HTMLElement;
  }

  it('oculta el hint de sin ubicación al reabrir con una ciudad manual', () => {
    weather.weatherIssue$.next('no-location');
    weather.weatherUnavailable$.next(true);
    weather.weatherData$.next(fallbackWeather());

    render();

    expect(root.querySelector('.city-hint')?.textContent).toContain(
      'No pudimos ubicarte automáticamente'
    );

    const city: CityOption = {
      name: 'Córdoba',
      latitude: 37.8916,
      longitude: -4.7728,
      admin1: 'Andalucía',
      country: 'España'
    };
    fixture.componentInstance.selectCity(city);
    weather.manualCity$.next(city);
    // Aunque el issue quedara pegado por error, con ciudad manual no debe mostrarse el hint
    weather.weatherIssue$.next('no-location');
    weather.weatherUnavailable$.next(false);
    weather.weatherData$.next({
      temperature: 17,
      feelsLike: 16,
      description: 'Despejado',
      location: 'Córdoba, Andalucía',
      weatherCode: 0,
      isFallback: false
    });
    fixture.detectChanges();

    fixture.componentInstance.openCitySelector();
    fixture.detectChanges();

    expect(root.querySelector('.city-current')?.textContent).toContain(
      'Usando: Córdoba, Andalucía'
    );
    expect(root.querySelector('.city-hint')).toBeNull();
  });

  it('oculta el hint de clima no disponible tras recuperarse y elegir una ciudad manual', () => {
    weather.weatherIssue$.next('weather-unavailable');
    weather.weatherUnavailable$.next(true);
    weather.weatherData$.next(fallbackWeather());

    render();

    expect(root.querySelector('.city-hint')?.textContent).toContain(
      'No pudimos obtener el clima'
    );

    const city: CityOption = {
      name: 'Córdoba',
      latitude: -31.4201,
      longitude: -64.1888,
      admin1: 'Córdoba',
      country: 'Argentina'
    };
    fixture.componentInstance.selectCity(city);
    weather.manualCity$.next(city);
    weather.weatherIssue$.next(null);
    weather.weatherUnavailable$.next(false);
    weather.weatherData$.next({
      temperature: 19,
      feelsLike: 18,
      description: 'Despejado',
      location: 'Córdoba, Argentina',
      weatherCode: 1,
      isFallback: false
    });
    fixture.detectChanges();

    expect(root.querySelector('.temperature')?.textContent).toContain('19.0°');

    fixture.componentInstance.openCitySelector();
    fixture.detectChanges();

    expect(root.querySelector('.city-current')?.textContent).toContain(
      'Usando: Córdoba, Argentina'
    );
    expect(root.querySelector('.city-hint')).toBeNull();
  });
});
