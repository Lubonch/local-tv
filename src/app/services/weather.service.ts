import { Injectable } from '@angular/core';
import { HttpClient } from '@angular/common/http';
import { BehaviorSubject, Observable, interval } from 'rxjs';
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

interface ReverseGeocodingResponse {
  results?: Array<{
    name: string;
    admin1?: string;
    country: string;
  }>;
}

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
    let position: GeolocationPosition | null = null;

    try {
      position = await this.getCurrentPosition();
      const weatherData = await this.fetchWeatherData(position.coords.latitude, position.coords.longitude);
      this.weatherDataSubject.next(weatherData);
      this.errorSubject.next(null);
      return; // ✅ Éxito con Open-Meteo
    } catch (error) {
      this.logger.error('Error obteniendo datos del clima con Open-Meteo:', error);
    }

    // 🔄 FALLBACK 1: Intentar wttr.in si Open-Meteo falló
    if (position) {
      try {
        const altWeatherUrl = `https://wttr.in/${position.coords.latitude},${position.coords.longitude}?format=j1&lang=es`;
        const altResponse = await this.http.get<any>(altWeatherUrl).toPromise();

        if (altResponse && altResponse.current_condition && altResponse.current_condition.length > 0) {
          const current = altResponse.current_condition[0];
          const tempC = parseInt(current.temp_C, 10);
          if (!isFinite(tempC)) {
            throw new Error('Temperatura inválida de wttr.in');
          }
          const feelsC = parseInt(current.FeelsLikeC, 10);
          const altWeatherData: WeatherData = {
            temperature: tempC,
            feelsLike: isFinite(feelsC) ? feelsC : tempC,
            description: current.weatherDesc?.[0]?.value || 'No disponible',
            location: altResponse.nearest_area?.[0]?.areaName?.[0]?.value || 'Tu ubicación',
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

  private async fetchWeatherData(lat: number, lon: number): Promise<WeatherData> {
    const weatherUrl = `https://api.open-meteo.com/v1/forecast?latitude=${lat}&longitude=${lon}&current=temperature_2m,apparent_temperature,weather_code&timezone=auto`;
    const geocodingUrl = `https://geocoding-api.open-meteo.com/v1/search?latitude=${lat}&longitude=${lon}&count=1&language=es&format=json`;

    // Obtener datos del clima
    const weatherResponse = await this.http.get<OpenMeteoResponse>(weatherUrl).toPromise();

    // Obtener nombre de ubicación (con fallback si falla)
    let location = 'Tu ubicación';
    try {
      const geoResponse = await this.http.get<any>(geocodingUrl).toPromise();
      if (geoResponse && geoResponse.results && geoResponse.results.length > 0) {
        const place = geoResponse.results[0];
        if (place.name) {
          location = place.admin1 ? `${place.name}, ${place.admin1}` : `${place.name}, ${place.country}`;
        }
      }
    } catch (geoError) {
      // Geocoding es opcional, mantener 'Tu ubicación'
    }

    if (!weatherResponse || !weatherResponse.current) {
      throw new Error('Respuesta inválida de Open-Meteo');
    }

    const rawTemperature = weatherResponse.current.temperature_2m;
    const rawFeelsLike = weatherResponse.current.apparent_temperature;
    if (typeof rawTemperature !== 'number' || !isFinite(rawTemperature)) {
      throw new Error('Temperatura inválida de Open-Meteo');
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
