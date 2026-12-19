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

interface Coordinates {
  latitude: number;
  longitude: number;
}

interface ApproximateLocation extends Coordinates {
  location?: string;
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

const IP_GEOJS_URL = 'https://get.geojs.io/v1/ip/geo.json';
const IP_WHOIS_URL = 'https://ipwho.is/';
const REVERSE_GEOCODING_URL = 'https://api.bigdatacloud.net/data/reverse-geocode-client';
const IP_TIMEOUT_MS = 5000;
const REVERSE_GEOCODING_TIMEOUT_MS = 4000;
const WEATHER_TIMEOUT_MS = 8000;

@Injectable({
  providedIn: 'root'
})
export class WeatherService {
  private weatherDataSubject = new BehaviorSubject<WeatherData | null>(null);
  public weatherData$: Observable<WeatherData | null> = this.weatherDataSubject.asObservable();

  private errorSubject = new BehaviorSubject<string | null>(null);
  public error$: Observable<string | null> = this.errorSubject.asObservable();

  private updateInterval: any;

  constructor(private http: HttpClient, private logger: LoggerService) { }

  async startWeatherUpdates(): Promise<void> {
    await this.updateWeather();

    this.updateInterval = setInterval(() => {
      this.updateWeather();
    }, environment.weatherUpdateInterval);
  }

  private async updateWeather(): Promise<void> {
    let coords: Coordinates | null = null;
    let approximateLocation: string | undefined;

    try {
      const position = await this.getCurrentPosition();
      coords = {
        latitude: position.coords.latitude,
        longitude: position.coords.longitude
      };
    } catch (error) {
      this.logger.warn('Geolocalización no disponible, intentando ubicación aproximada por IP:', error);
      const ipLocation = await this.getApproximateLocationByIp();
      if (ipLocation) {
        coords = {
          latitude: ipLocation.latitude,
          longitude: ipLocation.longitude
        };
        approximateLocation = ipLocation.location;
      }
    }

    if (coords) {
      try {
        const weatherData = await this.fetchWeatherData(
          coords.latitude,
          coords.longitude,
          approximateLocation
        );
        this.weatherDataSubject.next(weatherData);
        this.errorSubject.next(null);
        return; // ✅ Éxito con Open-Meteo
      } catch (error) {
        this.logger.error('Error obteniendo datos del clima con Open-Meteo:', error);
      }

      // 🔄 FALLBACK 1: Intentar wttr.in si Open-Meteo falló
      try {
        const altWeatherUrl = `https://wttr.in/${coords.latitude},${coords.longitude}?format=j1&lang=es`;
        const altResponse = await this.fetchWithTimeout<any>(altWeatherUrl, WEATHER_TIMEOUT_MS);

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
              approximateLocation ||
              'Tu ubicación',
            weatherCode: -1,
            isFallback: false
          };
          this.weatherDataSubject.next(altWeatherData);
          this.errorSubject.next(null);
          return; // ✅ Éxito con wttr.in
        } else {
          this.logger.warn('Respuesta inválida de wttr.in:', altResponse);
        }
      } catch (altError) {
        this.logger.warn('wttr.in también falló:', altError);
      }
    }

    // ❌ FALLBACK FINAL: Si todas las APIs fallaron
    this.logger.error('Todas las APIs de clima fallaron (Open-Meteo, wttr.in), usando datos de fallback');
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
  }

  private getCurrentPosition(): Promise<GeolocationPosition> {
    return new Promise((resolve, reject) => {
      if (!navigator.geolocation) {
        reject(new Error('Geolocalización no soportada'));
        return;
      }

      navigator.geolocation.getCurrentPosition(
        (position) => resolve(position),
        (error) => reject(error),
        {
          enableHighAccuracy: false,
          timeout: 10000,
          maximumAge: 300000
        }
      );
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
      const latitude = this.parseCoordinate(response?.latitude);
      const longitude = this.parseCoordinate(response?.longitude);
      if (latitude === null || longitude === null) {
        return null;
      }

      return {
        latitude,
        longitude,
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

      const latitude = this.parseCoordinate(response.latitude);
      const longitude = this.parseCoordinate(response.longitude);
      if (latitude === null || longitude === null) {
        return null;
      }

      return {
        latitude,
        longitude,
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
    fallbackLocation?: string
  ): Promise<WeatherData> {
    const weatherUrl = `https://api.open-meteo.com/v1/forecast?latitude=${lat}&longitude=${lon}&current=temperature_2m,apparent_temperature,weather_code&timezone=auto`;

    // Obtener datos del clima y nombre de ubicación en paralelo (el geocoding nunca rompe el clima)
    const [weatherResult, locationResult] = await Promise.allSettled([
      this.fetchWithTimeout<OpenMeteoResponse>(weatherUrl, WEATHER_TIMEOUT_MS),
      this.fetchLocationName(lat, lon)
    ]);

    if (weatherResult.status === 'rejected') {
      throw weatherResult.reason;
    }

    const weatherResponse = weatherResult.value;

    if (!weatherResponse || !weatherResponse.current) {
      throw new Error('Respuesta inválida de Open-Meteo');
    }

    const rawTemperature = weatherResponse.current.temperature_2m;
    const rawFeelsLike = weatherResponse.current.apparent_temperature;
    if (typeof rawTemperature !== 'number' || !isFinite(rawTemperature)) {
      throw new Error('Temperatura inválida de Open-Meteo');
    }

    let location = fallbackLocation || 'Tu ubicación';
    if (locationResult.status === 'fulfilled' && locationResult.value) {
      location = locationResult.value;
    }

    const weatherData: WeatherData = {
      temperature: Math.round(rawTemperature),
      feelsLike:
        typeof rawFeelsLike === 'number' && isFinite(rawFeelsLike)
          ? Math.round(rawFeelsLike)
          : Math.round(rawTemperature),
      description: this.getWeatherDescription(weatherResponse.current.weather_code),
      location: location,
      weatherCode: weatherResponse.current.weather_code,
      isFallback: false
    };

    return weatherData;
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

  private fetchWithTimeout<T>(url: string, timeoutMs: number): Promise<T> {
    return firstValueFrom(this.http.get<T>(url).pipe(timeout(timeoutMs)));
  }

  private parseCoordinate(value: unknown): number | null {
    if (typeof value !== 'number' && typeof value !== 'string') {
      return null;
    }
    const parsed = typeof value === 'string' ? Number(value.trim()) : value;
    return isFinite(parsed) && (Math.abs(parsed) <= 180) ? parsed : null;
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
