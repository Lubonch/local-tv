import { provideZonelessChangeDetection } from '@angular/core';
import { TestBed } from '@angular/core/testing';
import { provideHttpClient } from '@angular/common/http';
import { HttpTestingController, provideHttpClientTesting } from '@angular/common/http/testing';
import { WeatherService } from './weather.service';

const OPEN_METEO_URL = 'https://api.open-meteo.com/v1/forecast';
const GEOJS_URL = 'https://get.geojs.io/v1/ip/geo.json';
const IPWHO_URL = 'https://ipwho.is/';
const BIGDATACLOUD_URL = 'https://api.bigdatacloud.net/data/reverse-geocode-client';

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

describe('WeatherService', () => {
  let service: WeatherService;
  let httpMock: HttpTestingController;

  beforeEach(() => {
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

  it('con geolocalización denegada y todas las APIs de IP caídas usa el fallback final', async () => {
    mockGeolocationDenied();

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
});
