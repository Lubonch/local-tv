# Spec: static-build-and-deployment

## Purpose

Define la configuración de la aplicación web estática Angular 20 de `local-tv`, su despliegue automático a GitHub Pages desde `main`, el espejo estático local en `docs/` y la ejecución de la suite de pruebas unitarias.

## Requirements

### Requirement: Aplicación web estática Angular 20 standalone y zoneless

The system SHALL ejecutarse como una Single Page Application estática construida con Angular 20 en modo standalone y detección de cambios zoneless, con documento raíz en español y aviso explícito cuando JavaScript está deshabilitado.

#### Scenario: Arranque de la SPA y soporte noscript

- **WHEN** el navegador carga `index.html`
- **THEN** la aplicación se inicializa con `provideZonelessChangeDetection()` y `provideHttpClient()`, establece el título `Local TV — Tu canal personal` y el idioma `es`
- **AND** si JavaScript está deshabilitado, el navegador renderiza el bloque `<noscript>` indicando que JavaScript es requerido

### Requirement: Despliegue automático a GitHub Pages desde main

The system SHALL compilar y publicar automáticamente el build de producción en GitHub Pages en cada push a la rama `main` utilizando Node.js 20 y base-href `/local-tv/`.

#### Scenario: Pipeline de GitHub Actions en push a main

- **WHEN** se realiza un push a la rama `main`
- **THEN** el workflow `.github/workflows/deploy.yml` instala dependencias con `npm ci`, ejecuta `npm run build:prod` (`ng build --configuration production --base-href /local-tv/`) y despliega el artefacto `./dist/local-tv/browser` en el entorno `github-pages`

### Requirement: Espejo de build estático en docs y verificación unitaria

The system SHALL proveer scripts npm para regenerar el espejo estático en `docs/` (preservando `docs/technical-discovery/` e incluyendo `.nojekyll` desde `public/`) y para ejecutar la suite de pruebas unitarias con Karma y Jasmine.

#### Scenario: Generación local del espejo en docs preservando el technical seed

- **WHEN** un mantenedor ejecuta `npm run deploy`
- **THEN** el sistema ejecuta el build de producción con `--base-href /local-tv/`, limpia en `docs/` únicamente las entradas distintas de `technical-discovery` y copia `./dist/local-tv/browser/` en `docs/` conservando `docs/technical-discovery/` y los assets estáticos de `public/` (incluyendo `.nojekyll` y `favicon.ico`)

#### Scenario: Ejecución de pruebas unitarias del proyecto

- **WHEN** un mantenedor o entorno de CI ejecuta `npm test` (o `npx ng test --watch=false --browsers=ChromeHeadless`)
- **THEN** el sistema ejecuta la suite de specs unitarias configurada con Karma y Jasmine sobre `tsconfig.spec.json`
