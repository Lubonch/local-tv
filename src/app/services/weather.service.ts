import { Injectable } from '@angular/core';
import { HttpClient } from '@angular/common/http';
import { BehaviorSubject, Observable, firstValueFrom, timeout } from 'rxjs';
import { environment } from '../../environments/environment';
import { LoggerService } from './logger.service';

export interface WeatherData {
  temperature: number;
  feelsLike: number;
  description: string;
  location: string;
  weatherCode: number;
  isFallback?: boolean;
}

export interface CityOption {
  name: string;
  latitude: number;
  longitude: number;
  admin1?: string;
  country?: string;
}

export type WeatherIssue = 'no-location' | 'weather-unavailable';

interface Coordinates {
  latitude: number;
  longitude: number;
}

interface ApproximateLocation extends Coordinates {
  location?: string;
}

interface ResolvedLocation extends Coordinates {
  locationName?: string;
}

interface OpenMeteoResponse {
  current: {
    temperature_2m: number;
    apparent_temperature: number;
    weather_code: number;
  };
  current_units: {
    temperature_2m: string;
  };
}

interface GeoJsResponse {
  latitude?: string | number;
  longitude?: string | number;
  city?: string;
  region?: string;
  country?: string;
}

interface IpWhoIsResponse {
  success?: boolean;
  latitude?: number;
  longitude?: number;
  city?: string;
  region?: string;
  country?: string;
}

interface BigDataCloudResponse {
  city?: string;
  locality?: string;
  principalSubdivision?: string;
  countryName?: string;
}

interface OpenMeteoGeocodingResult {
  name?: unknown;
  latitude?: unknown;
  longitude?: unknown;
  admin1?: unknown;
  country?: unknown;
}

interface OpenMeteoGeocodingResponse {
  results?: OpenMeteoGeocodingResult[];
}

const IP_GEOJS_URL = 'https://get.geojs.io/v1/ip/geo.json';
const IP_WHOIS_URL = 'https://ipwho.is/';
const REVERSE_GEOCODING_URL = 'https://api.bigdatacloud.net/data/reverse-geocode-client';
const CITY_SEARCH_URL = 'https://geocoding-api.open-meteo.com/v1/search';
const MANUAL_CITY_STORAGE_KEY = 'local_tv_manual_city';
const IP_TIMEOUT_MS = 5000;
const REVERSE_GEOCODING_TIMEOUT_MS = 4000;
const CITY_SEARCH_TIMEOUT_MS = 6000;
const WEATHER_TIMEOUT_MS = 8000;
const GEOLOCATION_TIMEOUT_MS = 4500;
const GEOLOCATION_DECISION_GRACE_MS = 300;

@Injectable({
  providedIn: 'root'
})
export class WeatherService {
  private weatherDataSubject = new BehaviorSubject<WeatherData | null>(null);
  public weatherData$: Observable<WeatherData | null> = this.weatherDataSubject.asObservable();

  private errorSubject = new BehaviorSubject<string | null>(null);
  public error$: Observable<string | null> = this.errorSubject.asObservable();

  private weatherUnavailableSubject = new BehaviorSubject<boolean>(false);
  public weatherUnavailable$: Observable<boolean> = this.weatherUnavailableSubject.asObservable();

  private weatherIssueSubject = new BehaviorSubject<WeatherIssue | null>(null);
  public weatherIssue$: Observable<WeatherIssue | null> = this.weatherIssueSubject.asObservable();

  private manualCitySubject = new BehaviorSubject<CityOption | null>(null);
  public manualCity$: Observable<CityOption | null> = this.manualCitySubject.asObservable();

  private updateInterval: any;
  private locationRequestId = 0;
  private weatherRequestId = 0;

  constructor(private http: HttpClient, private logger: LoggerService) {
    this.manualCitySubject.next(this.readSavedCity());
  }

  async startWeatherUpdates(): Promise<void> {
    await this.updateWeather();

    this.updateInterval = setInterval(() => {
      this.updateWeather();
    }, environment.weatherUpdateInterval);
  }

  private async updateWeather(): Promise<void> {
    const manualCity = this.getSavedCity();
    if (manualCity) {
      this.manualCitySubject.next(manualCity);
      await this.loadWeatherForLocation(
        manualCity.latitude,
        manualCity.longitude,
        this.formatCityLabel(manualCity),
        true
      );
      return;
    }

    this.manualCitySubject.next(null);

    const locationRequestId = ++this.locationRequestId;
    const resolved = await this.resolveLocation((coords) => {
      if (locationRequestId !== this.locationRequestId) return;
      if (this.getSavedCity()) return;
      void this.loadWeatherForLocation(coords.latitude, coords.longitude);
    });

    if (locationRequestId !== this.locationRequestId) return;

    if (!resolved) {
      this.weatherRequestId++;
      this.publishWeatherUnavailable('no-location');
      return;
    }

    await this.loadWeatherForLocation(
      resolved.latitude,
      resolved.longitude,
      resolved.locationName
    );
  }

  private async loadWeatherForLocation(
    latitude: number,
    longitude: number,
    knownLocation?: string,
    preferKnownLocation: boolean = false
  ): Promise<void> {
    const weatherRequestId = ++this.weatherRequestId;

    try {
      const weatherData = await this.fetchWeatherData(
        latitude,
        longitude,
        knownLocation,
        preferKnownLocation
      );
      if (weatherRequestId !== this.weatherRequestId) return;
      this.weatherDataSubject.next(weatherData);
      this.errorSubject.next(null);
      this.weatherUnavailableSubject.next(false);
      this.weatherIssueSubject.next(null);
      return; // ✅ Éxito con Open-Meteo
    } catch (error) {
      this.logger.error('Error obteniendo datos del clima con Open-Meteo:', error);
    }

    // 🔄 FALLBACK 1: Intentar con wttr.in si Open-Meteo falló
    try {
      const altWeatherUrl = `https://wttr.in/${latitude},${longitude}?format=j1&lang=es`;
      const altResponse = await this.fetchWithTimeout<any>(altWeatherUrl, WEATHER_TIMEOUT_MS);

      if (weatherRequestId !== this.weatherRequestId) return;

      if (altResponse && altResponse.current_condition && altResponse.current_condition.length > 0) {
        const current = altResponse.current_condition[0];
        const tempC = parseFloat(current.temp_C);
        if (!isFinite(tempC)) {
          throw new Error('Temperatura inválida de wttr.in');
        }
        const feelsC = parseFloat(current.FeelsLikeC);
        const altWeatherData: WeatherData = {
          temperature: Math.round(tempC),
          feelsLike: isFinite(feelsC) ? Math.round(feelsC) : Math.round(tempC),
          description: current.weatherDesc?.[0]?.value || 'No disponible',
          location:
            altResponse.nearest_area?.[0]?.areaName?.[0]?.value ||
            knownLocation ||
            'Tu ubicación',
          weatherCode: -1,
          isFallback: false
        };
        this.weatherDataSubject.next(altWeatherData);
        this.errorSubject.next(null);
        this.weatherUnavailableSubject.next(false);
        this.weatherIssueSubject.next(null);
        return; // ✅ Éxito con wttr.in
      } else {
        this.logger.warn('Respuesta inválida de wttr.in:', altResponse);
      }
    } catch (altError) {
      if (weatherRequestId !== this.weatherRequestId) return;
      this.logger.warn('wttr.in también falló:', altError);
    }

    if (weatherRequestId !== this.weatherRequestId) return;

    // ❌ FALLBACK FINAL: Si todas las APIs fallaron
    this.logger.error('Todas las APIs de clima fallaron (Open-Meteo, wttr.in), usando datos de fallback');
    this.publishWeatherUnavailable('weather-unavailable');
  }

  private publishWeatherUnavailable(issue: WeatherIssue): void {
    const fallbackData: WeatherData = {
      temperature: 999,
      feelsLike: 999,
      description: 'Servicio temporalmente no disponible',
      location: 'Tu ubicación',
      weatherCode: -1,
      isFallback: true
    };
    this.weatherDataSubject.next(fallbackData);
    this.errorSubject.next(null);
    this.weatherUnavailableSubject.next(true);
    this.weatherIssueSubject.next(issue);
  }

  private async resolveLocation(
    onLatePrecise: (coords: Coordinates) => void
  ): Promise<ResolvedLocation | null> {
    const geolocationPromise = this.requestGeolocation(onLatePrecise);
    const early = await this.waitForEarlyResult(geolocationPromise, GEOLOCATION_DECISION_GRACE_MS);

    if (early.settled) {
      if (early.value) {
        return {
          latitude: early.value.latitude,
          longitude: early.value.longitude
        };
      }
      const ipLocation = await this.getApproximateLocationByIp();
      return ipLocation
        ? {
            latitude: ipLocation.latitude,
            longitude: ipLocation.longitude,
            locationName: ipLocation.location
          }
        : null;
    }

    const ipPromise = this.getApproximateLocationByIp();
    type TypedLocation =
      | { source: 'geo'; coords: Coordinates }
      | { source: 'ip'; ip: ApproximateLocation };
    const geoTyped: Promise<TypedLocation | null> = geolocationPromise.then((coords) =>
      coords ? { source: 'geo' as const, coords } : null
    );
    const ipTyped: Promise<TypedLocation | null> = ipPromise.then((ip) =>
      ip
        ? {
            source: 'ip' as const,
            ip
          }
        : null
    );

    const first = await this.firstResolved([geoTyped, ipTyped]);
    if (!first) {
      return null;
    }

    if (first.source === 'geo') {
      return {
        latitude: first.coords.latitude,
        longitude: first.coords.longitude
      };
    }

    // La IP resolvió primero: si la geolocalización llega después, mejorar la precisión.
    geoTyped.then((result) => {
      if (result && result.source === 'geo') {
        onLatePrecise(result.coords);
      }
    });

    return {
      latitude: first.ip.latitude,
      longitude: first.ip.longitude,
      locationName: first.ip.location
    };
  }

  private requestGeolocation(onLateSuccess: (coords: Coordinates) => void): Promise<Coordinates | null> {
    return new Promise((resolve) => {
      if (typeof navigator === 'undefined' || !navigator.geolocation) {
        resolve(null);
        return;
      }

      let settled = false;
      const timeoutId = setTimeout(() => {
        if (!settled) {
          settled = true;
          this.logger.warn('Geolocalización sin respuesta a tiempo, usando ubicación aproximada por IP');
          resolve(null);
        }
      }, GEOLOCATION_TIMEOUT_MS);

      navigator.geolocation.getCurrentPosition(
        (position) => {
          const coords = this.toCoordinates(
            position?.coords?.latitude,
            position?.coords?.longitude
          );
          if (!coords) {
            if (!settled) {
              settled = true;
              clearTimeout(timeoutId);
              resolve(null);
            }
            return;
          }

          if (!settled) {
            settled = true;
            clearTimeout(timeoutId);
            resolve(coords);
          } else {
            onLateSuccess(coords);
          }
        },
        (error) => {
          if (!settled) {
            settled = true;
            clearTimeout(timeoutId);
            this.logger.warn('Geolocalización no disponible, intentando ubicación aproximada por IP:', error);
            resolve(null);
          }
        },
        {
          enableHighAccuracy: false,
          timeout: GEOLOCATION_TIMEOUT_MS,
          maximumAge: 300000
        }
      );
    });
  }

  private waitForEarlyResult<T>(
    promise: Promise<T>,
    graceMs: number
  ): Promise<{ settled: boolean; value?: T }> {
    return new Promise((resolve) => {
      let done = false;
      const timer = setTimeout(() => {
        if (!done) {
          done = true;
          resolve({ settled: false });
        }
      }, graceMs);

      promise
        .then((value) => {
          if (!done) {
            done = true;
            clearTimeout(timer);
            resolve({ settled: true, value });
          }
        })
        .catch(() => {
          if (!done) {
            done = true;
            clearTimeout(timer);
            resolve({ settled: true, value: undefined });
          }
        });
    });
  }

  private firstResolved<T>(promises: Promise<T | null>[]): Promise<T | null> {
    return new Promise((resolve) => {
      let pending = promises.length;
      if (pending === 0) {
        resolve(null);
        return;
      }
      let finished = false;
      promises.forEach((promise) => {
        promise
          .then((value) => {
            if (finished) return;
            if (value !== null) {
              finished = true;
              resolve(value);
            } else if (--pending === 0) {
              finished = true;
              resolve(null);
            }
          })
          .catch(() => {
            if (finished) return;
            if (--pending === 0) {
              finished = true;
              resolve(null);
            }
          });
      });
    });
  }

  private async getApproximateLocationByIp(): Promise<ApproximateLocation | null> {
    const geojsLocation = await this.fetchApproximateLocationFromGeoJs();
    if (geojsLocation) {
      return geojsLocation;
    }

    return this.fetchApproximateLocationFromIpWhoIs();
  }

  private async fetchApproximateLocationFromGeoJs(): Promise<ApproximateLocation | null> {
    try {
      const response = await this.fetchWithTimeout<GeoJsResponse>(IP_GEOJS_URL, IP_TIMEOUT_MS);
      const coords = this.toCoordinates(response?.latitude, response?.longitude);
      if (!coords) {
        return null;
      }

      return {
        ...coords,
        location: this.formatLocation(response.city, response.region, response.country) ?? undefined
      };
    } catch (error) {
      this.logger.warn('get.geojs.io falló:', error);
      return null;
    }
  }

  private async fetchApproximateLocationFromIpWhoIs(): Promise<ApproximateLocation | null> {
    try {
      const response = await this.fetchWithTimeout<IpWhoIsResponse>(IP_WHOIS_URL, IP_TIMEOUT_MS);
      if (!response || response.success === false) {
        return null;
      }

      const coords = this.toCoordinates(response.latitude, response.longitude);
      if (!coords) {
        return null;
      }

      return {
        ...coords,
        location: this.formatLocation(response.city, response.region, response.country) ?? undefined
      };
    } catch (error) {
      this.logger.warn('ipwho.is falló:', error);
      return null;
    }
  }

  private async fetchWeatherData(
    lat: number,
    lon: number,
    fallbackLocation?: string,
    preferFallbackLocation: boolean = false
  ): Promise<WeatherData> {
    const weatherUrl = `https://api.open-meteo.com/v1/forecast?latitude=${lat}&longitude=${lon}&current=temperature_2m,apparent_temperature,weather_code&timezone=auto`;
    const weatherPromise = this.fetchWithTimeout<OpenMeteoResponse>(weatherUrl, WEATHER_TIMEOUT_MS);

    if (preferFallbackLocation) {
      const weatherResponse = await weatherPromise;
      return this.buildWeatherData(weatherResponse, fallbackLocation);
    }

    // Obtener datos del clima y nombre de ubicación en paralelo (el geocoding nunca rompe el clima)
    const [weatherResult, locationResult] = await Promise.allSettled([
      weatherPromise,
      this.fetchLocationName(lat, lon)
    ]);

    if (weatherResult.status === 'rejected') {
      throw weatherResult.reason;
    }

    const locationName =
      locationResult.status === 'fulfilled' && locationResult.value
        ? locationResult.value
        : fallbackLocation;

    return this.buildWeatherData(weatherResult.value, locationName);
  }

  private buildWeatherData(
    weatherResponse: OpenMeteoResponse,
    location?: string
  ): WeatherData {
    if (!weatherResponse || !weatherResponse.current) {
      throw new Error('Respuesta inválida de Open-Meteo');
    }

    const rawTemperature = weatherResponse.current.temperature_2m;
    const rawFeelsLike = weatherResponse.current.apparent_temperature;
    if (typeof rawTemperature !== 'number' || !isFinite(rawTemperature)) {
      throw new Error('Temperatura inválida de Open-Meteo');
    }

    return {
      temperature: Math.round(rawTemperature),
      feelsLike:
        typeof rawFeelsLike === 'number' && isFinite(rawFeelsLike)
          ? Math.round(rawFeelsLike)
          : Math.round(rawTemperature),
      description: this.getWeatherDescription(weatherResponse.current.weather_code),
      location: location || 'Tu ubicación',
      weatherCode: weatherResponse.current.weather_code,
      isFallback: false
    };
  }

  private async fetchLocationName(lat: number, lon: number): Promise<string | null> {
    try {
      const url = `${REVERSE_GEOCODING_URL}?latitude=${lat}&longitude=${lon}&localityLanguage=es`;
      const response = await this.fetchWithTimeout<BigDataCloudResponse>(
        url,
        REVERSE_GEOCODING_TIMEOUT_MS
      );
      if (!response) {
        return null;
      }

      return this.formatLocation(
        response.city || response.locality,
        response.principalSubdivision,
        response.countryName
      );
    } catch (geoError) {
      this.logger.warn('Geocodificación inversa falló:', geoError);
      return null;
    }
  }

  async searchCities(query: string): Promise<CityOption[]> {
    const name = query.trim();
    if (!name) {
      return [];
    }

    const url = `${CITY_SEARCH_URL}?name=${encodeURIComponent(name)}&count=5&language=es&format=json`;
    const response = await this.fetchWithTimeout<OpenMeteoGeocodingResponse>(
      url,
      CITY_SEARCH_TIMEOUT_MS
    );
    const results = Array.isArray(response?.results) ? response.results : [];

    return results
      .map((result) => this.toCityOption(result))
      .filter((city): city is CityOption => city !== null);
  }

  private toCityOption(result: OpenMeteoGeocodingResult | null | undefined): CityOption | null {
    if (!result || typeof result.name !== 'string' || !result.name.trim()) {
      return null;
    }
    const coords = this.toCoordinates(result.latitude, result.longitude);
    if (!coords) {
      return null;
    }

    const city: CityOption = {
      name: result.name.trim(),
      latitude: coords.latitude,
      longitude: coords.longitude
    };
    if (typeof result.admin1 === 'string' && result.admin1.trim()) {
      city.admin1 = result.admin1.trim();
    }
    if (typeof result.country === 'string' && result.country.trim()) {
      city.country = result.country.trim();
    }
    return city;
  }

  getSavedCity(): CityOption | null {
    const current = this.manualCitySubject.value;
    if (current) {
      return current;
    }
    const persisted = this.readSavedCity();
    if (persisted) {
      this.manualCitySubject.next(persisted);
    }
    return persisted;
  }

  async applyManualCity(city: CityOption): Promise<void> {
    const normalized = this.toCityOption(city);
    if (!normalized) {
      throw new Error('Ciudad inválida');
    }

    this.locationRequestId++;
    this.manualCitySubject.next(normalized);
    this.weatherIssueSubject.next(null);
    try {
      localStorage.setItem(MANUAL_CITY_STORAGE_KEY, JSON.stringify(normalized));
    } catch (error) {
      this.logger.warn('No se pudo guardar la ciudad en localStorage:', error);
    }

    await this.loadWeatherForLocation(
      normalized.latitude,
      normalized.longitude,
      this.formatCityLabel(normalized),
      true
    );
  }

  async clearManualCity(): Promise<void> {
    this.locationRequestId++;
    this.manualCitySubject.next(null);
    try {
      localStorage.removeItem(MANUAL_CITY_STORAGE_KEY);
    } catch (error) {
      this.logger.warn('No se pudo eliminar la ciudad de localStorage:', error);
    }

    await this.updateWeather();
  }

  formatCityLabel(city: CityOption): string {
    return this.formatLocation(city.name, city.admin1, city.country) ?? city.name;
  }

  private readSavedCity(): CityOption | null {
    try {
      if (typeof localStorage === 'undefined') {
        return null;
      }
      const raw = localStorage.getItem(MANUAL_CITY_STORAGE_KEY);
      if (!raw) {
        return null;
      }
      const parsed: unknown = JSON.parse(raw);
      return this.toCityOption(parsed as OpenMeteoGeocodingResult | null);
    } catch (error) {
      return null;
    }
  }

  private fetchWithTimeout<T>(url: string, timeoutMs: number): Promise<T> {
    return firstValueFrom(this.http.get<T>(url).pipe(timeout(timeoutMs)));
  }

  private toCoordinates(latitude: unknown, longitude: unknown): Coordinates | null {
    const lat = this.parseCoordinate(latitude);
    const lon = this.parseCoordinate(longitude);
    if (lat === null || lon === null || Math.abs(lat) > 90) {
      return null;
    }
    return { latitude: lat, longitude: lon };
  }

  private parseCoordinate(value: unknown): number | null {
    if (typeof value !== 'number' && typeof value !== 'string') {
      return null;
    }
    const parsed = typeof value === 'string' ? Number(value.trim()) : value;
    if (typeof value === 'string' && value.trim() === '') {
      return null;
    }
    return isFinite(parsed) && Math.abs(parsed) <= 180 ? parsed : null;
  }

  private formatLocation(city?: string, region?: string, country?: string): string | null {
    const cleanCity = city?.trim();
    const cleanRegion = region?.trim();
    const cleanCountry = country?.trim();

    if (cleanCity && cleanRegion && cleanCity.toLowerCase() !== cleanRegion.toLowerCase()) {
      return `${cleanCity}, ${cleanRegion}`;
    }
    if (cleanCity) {
      if (cleanCountry && cleanCity.toLowerCase() !== cleanCountry.toLowerCase()) {
        return `${cleanCity}, ${cleanCountry}`;
      }
      return cleanCity;
    }
    return cleanRegion || null;
  }

  private getWeatherDescription(code: number): string {
    const descriptions: { [key: number]: string } = {
      0: 'Despejado',
      1: 'Mayormente despejado',
      2: 'Parcialmente nublado',
      3: 'Nublado',
      45: 'Niebla',
      48: 'Niebla helada',
      51: 'Llovizna ligera',
      53: 'Llovizna moderada',
      55: 'Llovizna densa',
      61: 'Lluvia ligera',
      63: 'Lluvia moderada',
      65: 'Lluvia intensa',
      71: 'Nevada ligera',
      73: 'Nevada moderada',
      75: 'Nevada intensa',
      77: 'Granizo',
      80: 'Chubascos ligeros',
      81: 'Chubascos moderados',
      82: 'Chubascos violentos',
      85: 'Nieve ligera',
      86: 'Nieve intensa',
      95: 'Tormenta',
      96: 'Tormenta con granizo ligero',
      99: 'Tormenta con granizo intenso'
    };
    return descriptions[code] || 'Desconocido';
  }

  stopWeatherUpdates(): void {
    if (this.updateInterval) {
      clearInterval(this.updateInterval);
      this.updateInterval = null;
    }
  }

  getCurrentWeatherData(): WeatherData | null {
    return this.weatherDataSubject.value;
  }
}
