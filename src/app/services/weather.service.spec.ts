import { provideZonelessChangeDetection } from '@angular/core';
import { TestBed } from '@angular/core/testing';
import { provideHttpClient } from '@angular/common/http';
import { HttpTestingController, provideHttpClientTesting } from '@angular/common/http/testing';
import { WeatherService, WeatherIssue } from './weather.service';

const OPEN_METEO_URL = 'https://api.open-meteo.com/v1/forecast';
const GEOJS_URL = 'https://get.geojs.io/v1/ip/geo.json';
const IPWHO_URL = 'https://ipwho.is/';
const BIGDATACLOUD_URL = 'https://api.bigdatacloud.net/data/reverse-geocode-client';
const GEOCODING_URL = 'https://geocoding-api.open-meteo.com/v1/search';
const MANUAL_CITY_STORAGE_KEY = 'local_tv_manual_city';

function openMeteoResponse(temperature = 27.6, feelsLike = 26.4) {
  return {
    current: {
      temperature_2m: temperature,
      apparent_temperature: feelsLike,
      weather_code: 1
    },
    current_units: {
      temperature_2m: '°C'
    }
  };
}

function settle(): Promise<void> {
  return new Promise((resolve) => setTimeout(resolve, 0));
}

function wait(ms: number): Promise<void> {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

describe('WeatherService', () => {
  let service: WeatherService;
  let httpMock: HttpTestingController;

  beforeEach(() => {
    localStorage.clear();
    TestBed.configureTestingModule({
      providers: [
        provideZonelessChangeDetection(),
        provideHttpClient(),
        provideHttpClientTesting()
      ]
    });

    service = TestBed.inject(WeatherService);
    httpMock = TestBed.inject(HttpTestingController);
  });

  afterEach(() => {
    service?.stopWeatherUpdates();
    httpMock.verify();
    delete (navigator as any).geolocation;
    localStorage.clear();
  });

  function mockGeolocationSuccess(latitude = -34.6037, longitude = -58.3816): void {
    Object.defineProperty(navigator, 'geolocation', {
      configurable: true,
      value: {
        getCurrentPosition: (success: PositionCallback) =>
          success({ coords: { latitude, longitude } } as GeolocationPosition)
      }
    });
  }

  function mockGeolocationDenied(): void {
    Object.defineProperty(navigator, 'geolocation', {
      configurable: true,
      value: {
        getCurrentPosition: (_success: PositionCallback, error?: PositionErrorCallback) =>
          error?.({ code: 1, message: 'User denied geolocation' } as GeolocationPositionError)
      }
    });
  }

  function mockGeolocationPending(): { succeed: (lat: number, lon: number) => void } {
    let successCallback: PositionCallback | undefined;
    Object.defineProperty(navigator, 'geolocation', {
      configurable: true,
      value: {
        getCurrentPosition: (success: PositionCallback) => {
          successCallback = success;
        }
      }
    });
    return {
      succeed: (lat: number, lon: number) =>
        successCallback?.({
          coords: { latitude: lat, longitude: lon }
        } as GeolocationPosition)
    };
  }

  function expectOpenMeteo() {
    return httpMock.expectOne((req) => req.url.startsWith(OPEN_METEO_URL));
  }

  function expectBigDataCloud() {
    return httpMock.expectOne((req) => req.url.startsWith(BIGDATACLOUD_URL));
  }

  it('usa la geolocalización del navegador y obtiene una temperatura válida', async () => {
    mockGeolocationSuccess();

    const started = service.startWeatherUpdates();
    await settle();

    expectOpenMeteo().flush(openMeteoResponse());
    expectBigDataCloud().flush({
      city: 'Buenos Aires',
      locality: 'Buenos Aires',
      principalSubdivision: 'Ciudad Autónoma de Buenos Aires',
      countryName: 'Argentina'
    });

    await started;

    const data = service.getCurrentWeatherData();
    expect(data).not.toBeNull();
    expect(data!.isFallback).toBeFalsy();
    expect(data!.temperature).toBe(28);
    expect(data!.feelsLike).toBe(26);
    expect(data!.location).toBe('Buenos Aires, Ciudad Autónoma de Buenos Aires');
  });

  it('con geolocalización denegada usa la ubicación aproximada por IP y devuelve temperatura', async () => {
    mockGeolocationDenied();

    const started = service.startWeatherUpdates();
    await settle();

    httpMock.expectOne(GEOJS_URL).flush({
      latitude: '-34.6037',
      longitude: '-58.3816',
      city: 'Buenos Aires',
      region: 'Ciudad Autónoma de Buenos Aires',
      country: 'Argentina'
    });
    await settle();

    expectOpenMeteo().flush(openMeteoResponse(21.2, 20.1));
    expectBigDataCloud().flush({
      city: 'Buenos Aires',
      principalSubdivision: 'Ciudad Autónoma de Buenos Aires',
      countryName: 'Argentina'
    });

    await started;

    const data = service.getCurrentWeatherData();
    expect(data).not.toBeNull();
    expect(data!.isFallback).toBeFalsy();
    expect(data!.temperature).toBe(21);
    expect(data!.location).toBe('Buenos Aires, Ciudad Autónoma de Buenos Aires');
  });

  it('si get.geojs.io falla, usa ipwho.is para la ubicación aproximada', async () => {
    mockGeolocationDenied();

    const started = service.startWeatherUpdates();
    await settle();

    httpMock
      .expectOne(GEOJS_URL)
      .flush({}, { status: 500, statusText: 'Server Error' });
    await settle();

    httpMock.expectOne(IPWHO_URL).flush({
      success: true,
      latitude: -31.4201,
      longitude: -64.1888,
      city: 'Córdoba',
      region: 'Córdoba',
      country: 'Argentina'
    });
    await settle();

    expectOpenMeteo().flush(openMeteoResponse(18.4, 17.2));
    expectBigDataCloud().flush({
      city: 'Córdoba',
      principalSubdivision: 'Córdoba',
      countryName: 'Argentina'
    });

    await started;

    const data = service.getCurrentWeatherData();
    expect(data!.isFallback).toBeFalsy();
    expect(data!.temperature).toBe(18);
    expect(data!.location).toBe('Córdoba, Argentina');
  });

  it('con geolocalización denegada y todas las APIs de IP caídas usa el fallback final indicando falta de ubicación', async () => {
    mockGeolocationDenied();

    let unavailable = false;
    const issues: (WeatherIssue | null)[] = [];
    const unavailableSub = service.weatherUnavailable$.subscribe((value) => {
      unavailable = value;
    });
    const issueSub = service.weatherIssue$.subscribe((value) => {
      issues.push(value);
    });

    const started = service.startWeatherUpdates();
    await settle();

    httpMock
      .expectOne(GEOJS_URL)
      .flush({}, { status: 503, statusText: 'Service Unavailable' });
    await settle();

    httpMock
      .expectOne(IPWHO_URL)
      .flush({}, { status: 503, statusText: 'Service Unavailable' });

    await started;

    const data = service.getCurrentWeatherData();
    expect(data).not.toBeNull();
    expect(data!.isFallback).toBeTrue();
    expect(data!.temperature).toBe(999);
    expect(data!.location).toBe('Tu ubicación');
    expect(unavailable).toBeTrue();
    expect(issues[issues.length - 1]).toBe('no-location');
    unavailableSub.unsubscribe();
    issueSub.unsubscribe();
  });

  it('si la ubicación se resuelve pero fallan Open-Meteo y wttr.in indica clima no disponible', async () => {
    mockGeolocationSuccess();

    let unavailable = false;
    const issues: (WeatherIssue | null)[] = [];
    const unavailableSub = service.weatherUnavailable$.subscribe((value) => {
      unavailable = value;
    });
    const issueSub = service.weatherIssue$.subscribe((value) => {
      issues.push(value);
    });

    const started = service.startWeatherUpdates();
    await settle();

    expectOpenMeteo().flush({}, { status: 503, statusText: 'Service Unavailable' });
    expectBigDataCloud().flush({
      city: 'Buenos Aires',
      principalSubdivision: 'Ciudad Autónoma de Buenos Aires',
      countryName: 'Argentina'
    });
    await settle();

    httpMock
      .expectOne((req) => req.url.startsWith('https://wttr.in/'))
      .flush({}, { status: 503, statusText: 'Service Unavailable' });

    await started;

    const data = service.getCurrentWeatherData();
    expect(data).not.toBeNull();
    expect(data!.isFallback).toBeTrue();
    expect(data!.temperature).toBe(999);
    expect(unavailable).toBeTrue();
    expect(issues[issues.length - 1]).toBe('weather-unavailable');

    // Al recuperarse Open-Meteo se limpia el issue pendiente
    const recovery = service.clearManualCity();
    await settle();

    expectOpenMeteo().flush(openMeteoResponse(22.1, 21.0));
    expectBigDataCloud().flush({
      city: 'Buenos Aires',
      principalSubdivision: 'Ciudad Autónoma de Buenos Aires',
      countryName: 'Argentina'
    });
    await recovery;

    expect(unavailable).toBeFalse();
    expect(issues[issues.length - 1]).toBeNull();
    expect(service.getCurrentWeatherData()!.temperature).toBe(22);
    unavailableSub.unsubscribe();
    issueSub.unsubscribe();
  });

  it('si la geocodificación inversa falla, mantiene la temperatura válida', async () => {
    mockGeolocationSuccess();

    const started = service.startWeatherUpdates();
    await settle();

    expectOpenMeteo().flush(openMeteoResponse(30.2, 29.8));
    expectBigDataCloud().flush({}, { status: 500, statusText: 'Server Error' });

    await started;

    const data = service.getCurrentWeatherData();
    expect(data).not.toBeNull();
    expect(data!.isFallback).toBeFalsy();
    expect(data!.temperature).toBe(30);
    expect(data!.location).toBe('Tu ubicación');
  });

  it('con geolocalización sin respuesta cae rápido a IP y mejora cuando llega la posición precisa', async () => {
    const geo = mockGeolocationPending();

    const started = service.startWeatherUpdates();
    await wait(360);

    httpMock.expectOne(GEOJS_URL).flush({
      latitude: '-34.6037',
      longitude: '-58.3816',
      city: 'Buenos Aires',
      region: 'Ciudad Autónoma de Buenos Aires',
      country: 'Argentina'
    });
    await settle();

    const ipForecast = expectOpenMeteo();
    expect(ipForecast.request.url).toContain('latitude=-34.6037');
    ipForecast.flush(openMeteoResponse(21.2, 20.1));
    expectBigDataCloud().flush({
      city: 'Buenos Aires',
      principalSubdivision: 'Ciudad Autónoma de Buenos Aires',
      countryName: 'Argentina'
    });

    await started;
    expect(service.getCurrentWeatherData()?.temperature).toBe(21);

    geo.succeed(-31.4201, -64.1888);
    await settle();

    const preciseForecast = expectOpenMeteo();
    expect(preciseForecast.request.url).toContain('latitude=-31.4201');
    expect(preciseForecast.request.url).toContain('longitude=-64.1888');
    preciseForecast.flush(openMeteoResponse(17.6, 16.2));
    expectBigDataCloud().flush({
      city: 'Córdoba',
      principalSubdivision: 'Córdoba',
      countryName: 'Argentina'
    });
    await settle();

    const data = service.getCurrentWeatherData();
    expect(data!.temperature).toBe(18);
    expect(data!.location).toBe('Córdoba, Argentina');
  });

  it('si geolocalización e IP fallan permite buscar y elegir una ciudad manual y la persiste', async () => {
    mockGeolocationDenied();

    let unavailable = false;
    const issues: (WeatherIssue | null)[] = [];
    const unavailableSub = service.weatherUnavailable$.subscribe((value) => {
      unavailable = value;
    });
    const issueSub = service.weatherIssue$.subscribe((value) => {
      issues.push(value);
    });

    const started = service.startWeatherUpdates();
    await settle();
    httpMock
      .expectOne(GEOJS_URL)
      .flush({}, { status: 503, statusText: 'Service Unavailable' });
    await settle();
    httpMock
      .expectOne(IPWHO_URL)
      .flush({}, { status: 503, statusText: 'Service Unavailable' });
    await started;

    expect(unavailable).toBeTrue();
    expect(issues[issues.length - 1]).toBe('no-location');

    const searchPromise = service.searchCities('Córdoba');
    const searchReq = httpMock.expectOne((req) => req.url.startsWith(GEOCODING_URL));
    expect(searchReq.request.url).toContain('name=C%C3%B3rdoba');
    expect(searchReq.request.url).toContain('count=5');
    expect(searchReq.request.url).toContain('language=es');
    searchReq.flush({
      results: [
        {
          name: 'Córdoba',
          latitude: -31.4201,
          longitude: -64.1888,
          admin1: 'Córdoba',
          country: 'Argentina'
        }
      ]
    });

    const cities = await searchPromise;
    expect(cities.length).toBe(1);
    expect(cities[0].name).toBe('Córdoba');

    const applyPromise = service.applyManualCity(cities[0]);
    await settle();

    const forecast = expectOpenMeteo();
    expect(forecast.request.url).toContain('latitude=-31.4201');
    expect(forecast.request.url).toContain('longitude=-64.1888');
    forecast.flush(openMeteoResponse(19.4, 18.2));
    await applyPromise;

    expect(unavailable).toBeFalse();
    expect(issues[issues.length - 1]).toBeNull();
    const data = service.getCurrentWeatherData();
    expect(data!.temperature).toBe(19);
    expect(data!.location).toBe('Córdoba, Argentina');
    httpMock.expectNone((req) => req.url.startsWith(BIGDATACLOUD_URL));

    const stored = JSON.parse(localStorage.getItem(MANUAL_CITY_STORAGE_KEY) ?? 'null');
    expect(stored.name).toBe('Córdoba');
    expect(stored.latitude).toBe(-31.4201);
    expect(stored.longitude).toBe(-64.1888);
    expect(service.getSavedCity()?.name).toBe('Córdoba');
    unavailableSub.unsubscribe();
    issueSub.unsubscribe();
  });

  it('usa la ciudad manual guardada como ubicación preferida y permite limpiarla', async () => {
    mockGeolocationDenied();
    localStorage.setItem(
      MANUAL_CITY_STORAGE_KEY,
      JSON.stringify({
        name: 'Madrid',
        latitude: 40.4168,
        longitude: -3.7038,
        country: 'España'
      })
    );

    const started = service.startWeatherUpdates();
    await settle();

    const manualForecast = expectOpenMeteo();
    expect(manualForecast.request.url).toContain('latitude=40.4168');
    expect(manualForecast.request.url).toContain('longitude=-3.7038');
    manualForecast.flush(openMeteoResponse(15.3, 14.1));
    await started;

    expect(service.getCurrentWeatherData()!.temperature).toBe(15);
    expect(service.getCurrentWeatherData()!.location).toBe('Madrid, España');
    httpMock.expectNone((req) => req.url.startsWith(GEOJS_URL));

    const clearPromise = service.clearManualCity();
    await settle();

    expect(localStorage.getItem(MANUAL_CITY_STORAGE_KEY)).toBeNull();
    httpMock.expectOne(GEOJS_URL).flush({
      latitude: '-34.6037',
      longitude: '-58.3816',
      city: 'Buenos Aires',
      region: 'Ciudad Autónoma de Buenos Aires',
      country: 'Argentina'
    });
    await settle();

    const autoForecast = expectOpenMeteo();
    expect(autoForecast.request.url).toContain('latitude=-34.6037');
    autoForecast.flush(openMeteoResponse(25.1, 24.2));
    expectBigDataCloud().flush({
      city: 'Buenos Aires',
      principalSubdivision: 'Ciudad Autónoma de Buenos Aires',
      countryName: 'Argentina'
    });
    await clearPromise;

    expect(service.getCurrentWeatherData()!.temperature).toBe(25);
    expect(service.getSavedCity()).toBeNull();
  });

  it('no busca ciudades con consulta vacía', async () => {
    const cities = await service.searchCities('   ');
    expect(cities).toEqual([]);
    httpMock.expectNone((req) => req.url.startsWith(GEOCODING_URL));
  });
});
