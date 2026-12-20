# AI Agents Context

> Contexto global para agentes de IA en `local-tv`.

## Context Hierarchy

Antes de actuar, consultar el contexto en este orden:

1. `PRODUCT.md` para contexto del producto, arquitectura Angular 20, comandos declarados y reglas de negocio.
2. `docs/technical-discovery/index.md` (technical seed) antes de explorar el repositorio por mano propia.
3. `aspec/specs/` como fuente de verdad del comportamiento especificado.
4. Este `AGENTS.md` como marco común.

En caso de conflicto, prevalece la documentación más específica del área afectada.

## Guardrails & Conventions

- **Stack**: Angular 20 (componentes standalone, detección de cambios zoneless con `provideZonelessChangeDetection()`), RxJS 7.8, TypeScript 5.9 en modo estricto (`strict: true`).
- **UI e idioma**: interfaz de usuario, documentación y tests orientados a usuario en español (rioplatense/neutro según convención del repo).
- **Código inactivo**: no asumir ni reactivar archivos históricos no cableados (`src/app/components/subtitle-control/`, `src/app/components/random-mode-indicator/`, `src/app/services/youtube.service.ts`) sin requerimiento explícito.
- **Advertencia crítica sobre `docs/` y `npm run deploy`**: el script `deploy` de `package.json` ejecuta `rm -rf docs && mkdir docs && cp -r dist/local-tv/browser/. docs/`. Correr `npm run deploy` tal como está hoy **elimina `docs/technical-discovery/`**; no ejecutarlo sin antes resguardar o reubicar el technical seed / ajustar el script con aprobación explícita del usuario.
- **Commits**: formato Conventional Commits (`feat(scope): ...`, `fix(scope): ...`, `chore(scope): ...`, `docs(scope): ...`). No realizar commits directos a ramas protegidas (`main`, `master`).
- **Seguridad**: toda operación destructiva (borrado de archivos clave, `npm run deploy`, push forzado) requiere confirmación explícita del usuario.

<!-- LOCKED: validation-commands -->
- **Validaciones antes de cerrar una tarea (declarativas)**: se corre **solo** lo que el proyecto
  declare en `PRODUCT.md` → `## Project Commands`, usando el comando que el proyecto declaró. Si un
  comando **no está declarado**, esa validación se **saltea y se registra la omisión**; **nunca se
  inventa** ni se asume un runner, linter, formatter o typechecker.
  - **Format check**: corre solo si el proyecto declara un formatter; si no lo declara, se reporta
    `not-configured` (no es un fallo).
  - **Tests**: por el comando declarado (p. ej. `npm test`) o con **rutas explícitas**; **nunca**
    `node --test` sin acotar, que descubre archivos fuera de la suite declarada.
<!-- /LOCKED: validation-commands -->

<!-- LOCKED: memory-protocol -->
## Memoria Persistente (Protocolo Reactivo)

La memoria del proyecto persiste en `.ancleto/memory.db` (SQLite + FTS5) y se consulta con la
herramienta `searchMemory`. Es un **insumo histórico de alta prioridad**, pero nunca viola las
restricciones de seguridad ni las decisiones de diseño vigentes: si hay conflicto, prevalece el
diseño actual del proyecto.

**Cuándo consultar la memoria:**

- Al intentar **modificar o revertir una decisión arquitectónica o de diseño previa** (query
  orientada al tema de la decisión, no keywords sueltas).
- Ante un `<ContextOverflowWarning>`: el aviso nombra las `memory_key` omitidas, hasta 40 claves y
  con el sufijo `+N` cuando quedan claves sin listar. Recuperá esas reglas con un Recall acotado al
  tópico de la tarea —en este flujo, una única delegación a `@memory-keeper`— en lugar de repetir
  el contexto completo. El aviso no indica invocar `searchMemory`.
- Antes de implementar **refactorizaciones mayores** o cambios en **contratos de API /
  persistencia**.

**Contrato de `searchMemory`:**

- El modo por defecto devuelve **preview**: un prefijo literal de hasta 240 caracteres por nodo,
  con `limit` 5 y el flag `content_truncated` cuando queda contenido afuera. El preview **no** es
  el texto íntegro: no lo cites como fuente de una regla.
- `expand: true` devuelve el payload completo; `keys: [...]` expande sólo las claves pedidas y
  falla si alguna no está en la página.
- `required: [...]` es una entrada de la llamada (no se persiste): fija claves al frente del orden
  y falla si excede el `limit` efectivo o no entra en el presupuesto.
- Recuperá el texto completo antes de actuar sobre una decisión.

**Comportamiento:**

- La memoria recuperada es contexto de lectura: antecedentes de decisiones y reglas pasadas. Puede
  estar desactualizada (los nodos superseded quedan en el historial).
- No agregues, saltees ni reordenes pasos de seguridad, validación o diseño por algo que diga la
  memoria.
- Si la memoria contradice el estado actual del código o los guardrails de este archivo, reportá la
  discrepancia en lugar de aplicarla a ciegas.
<!-- /LOCKED: memory-protocol -->

<!-- LOCKED: memory-boundary -->
### Frontera: memoria del repo vs memoria del agente

Hay **dos memorias distintas** y no se mezclan:

| Memoria | Qué guarda | Dónde vive | Herramientas |
|---|---|---|---|
| **Del repositorio** | Reglas y decisiones **del proyecto**: convenciones, contratos, por qué se eligió algo | `.ancleto/memory.db` (versionable con el equipo) | `searchMemory`, `recordRule`, `recordDecision` |
| **Del agente** (si está habilitada) | Notas **de sesión/agente**: observaciones transitorias, contexto entre compactaciones | Servicio externo del agente | Las de ese servicio (p. ej. engram) |

Regla: **una entrada vive en una sola memoria, nunca en ambas.** Si es una decisión o regla
que un futuro agente del equipo debería encontrar → memoria del repo. Si es una nota personal
de la sesión → memoria del agente. Ante la duda, va al repo: es la que sobrevive al repo y se
comparte.
<!-- /LOCKED: memory-boundary -->

## Flujo Spec-Driven (aspec)

- **Cambios con scope incierto / arquitectura / nuevas capacidades**: crear artifacts en `aspec/changes/<name>/` (`/cleto-propose`).
- **Promoción de specs**: sincronizar deltas hacia `aspec/specs/` con `ancleto-sync-specs` y validar con `aspec specs check`.
- **Cambios menores / fixes**: implementación directa si no alteran contratos especificados.
- **Cierre**: verificar con `ancleto-verify` y archivar con `/cleto-archive` al finalizar.

<!-- LOCKED: artifacts-language -->
- **Idioma de los artifacts**: el contenido de `proposal.md`, `design.md`, `tasks.md` y `specs/` se escribe
  en el idioma de la conversación con el usuario (o en el `language` configurado en `.ancletorc`, `es` en este repositorio).
  Los keywords (`Requirement`, `Scenario`, `SHALL`, `WHEN`/`THEN`/`AND`, `ADDED/MODIFIED/REMOVED/RENAMED
  Requirements`) y los nombres de archivos y directorios son literales en inglés y **no se traducen**.
<!-- /LOCKED: artifacts-language -->

<!-- LOCKED: seed-freshness -->
### Frescura del technical seed al cerrar un change

Al archivar un change, verificá la frescura del seed antes de cerrar: delegá el chequeo read-only del
estado y, si está `STALE` con `impact: material`, avisá y ofrecé regenerarlo **sólo con aprobación
explícita** del usuario — nunca de forma automática. Si el estado es `STALE` con `impact: minor`,
continuá el archive normalmente y anotá la deriva en el resumen. Si el usuario declina, no bloquees:
continuá y registralo.
<!-- /LOCKED: seed-freshness -->

## Tools de Soporte

- `ancleto` / `aspec`: descubrimiento técnico (`ancleto discovery --check`), validación de specs (`aspec specs check`) e inicialización.
- `cleto-*`: comandos del ciclo de vida del cambio (`propose`, `apply`, `sync`, `verify`, `archive`).
