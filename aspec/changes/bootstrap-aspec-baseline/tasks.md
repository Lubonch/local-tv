# Tasks: Baseline Ancleto (aspec) specs para Local TV

## Fase 1: Revisión de alcance y decisiones

- [x] Revisar y aprobar los límites de las 6 capacidades propuestas en `proposal.md` (`folder-selection-and-scanning`, `playlist-and-playback`, `tv-osd-and-channel-banner`, `channel-grid-osd`, `clock-and-weather-overlay`, `static-build-and-deployment`).
- [x] Confirmar en `proposal.md` → `## Decisiones` el idioma de artifacts (`es` con keywords literales en inglés), la exclusión de código inactivo (`subtitle-control`, `random-mode-indicator`, `youtube.service.ts`) y actualizar el `Estado` de las decisiones aprobadas a `aprobado` (y enmendar `aspec-scaffolding-deferral`).
- [x] Confirmar que la iniciativa incluye el scaffolding raíz completo de Ancleto (`AGENTS.md`, `PRODUCT.md`, `.ancletorc` y `docs/technical-discovery/`).

## Fase 2: Promoción de delta specs a fuente de verdad

- [x] Ejecutar `ancleto-sync-specs` sobre el cambio `bootstrap-aspec-baseline` para crear los 6 archivos canónicos en `aspec/specs/<capability>/spec.md`.
- [x] Completar la sección de propósito breve (`Purpose`) en cada archivo creado bajo `aspec/specs/<capability>/spec.md`.

## Fase 3: Scaffolding raíz de Ancleto en el repositorio

- [x] Inicializar `AGENTS.md` en la raíz del repositorio incluyendo el bloque `LOCKED: artifacts-language` (`es` + keywords literales en inglés) y convenciones del stack Angular 20.
- [x] Crear `PRODUCT.md` declarando estructura, reglas de negocio, riesgos operativos y `## Project Commands` (`npm test`, `npm run build:prod`, `npm run deploy`, etc.).
- [x] Crear `.ancletorc` con configuración de proyecto (`language: "es"`, `discovery.outputDir: "docs/technical-discovery"`, excluyendo los archivos del espejo estático de GitHub Pages en `docs/` y `screenshots/**`).
- [x] Ejecutar `ancleto discovery --compress` y generar el technical seed completo en español bajo `docs/technical-discovery/` (8 documentos raíz, dossiers focalizados y `seed-map.json`), documentando el riesgo de colisión con `npm run deploy`.

## Fase 4: Verificación y cierre

- [x] Ejecutar `aspec specs check --change bootstrap-aspec-baseline` y `aspec specs check` para verificar que todos los delta specs y los specs canónicos en `aspec/specs/` usan exclusivamente keywords en inglés (`### Requirement:`, `#### Scenario:`, `**WHEN**`, `**THEN**`, `SHALL`).
- [x] Ejecutar `ancleto discovery --check` y confirmar estado `READY` (`seedMapPresent: true`).
- [x] Verificar con `git status` que no se introdujeron cambios en código de producción (`src/`, `package.json`, `.github/workflows/deploy.yml`).
- [ ] Ejecutar `ancleto-verify` y archivar el cambio con `ancleto-archive` cuando el owner confirme el cierre y PR.
