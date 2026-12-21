## ADDED Requirements

### Requirement: PortMaster-compliant installable package structure

The system SHALL generar un paquete instalable `.zip` conforme a las convenciones de PortMaster para `aarch64` que incluya el script de lanzamiento `Local TV.sh` (con saltos de línea `LF`), metadatos (`port.json`, `gameinfo.xml`, `screenshot.png` de 640x480), el binario nativo, las librerías compartidas requeridas en `libs.aarch64/`, las licencias correspondientes en `licenses/`, la plantilla `config.ini` y la guía de `channels/`.

#### Scenario: Ready-to-install PortMaster zip verification

- **WHEN** se ejecuta el script de empaquetado de PortMaster
- **THEN** el archivo `.zip` resultante contiene la estructura válida de PortMaster (`Local TV.sh` en formato `LF`, `localtv/port.json` con JSON válido y `"min_glibc": "2.31"`, `localtv/libs.aarch64/`, `localtv/licenses/`, `localtv/config.ini` y `localtv/channels/README.txt`) junto con su archivo de verificación `.sha256`

### Requirement: Automated GitHub Releases workflow for PortMaster

The system SHALL proveer un workflow automatizado de GitHub Actions (`.github/workflows/release-portmaster.yml`) que compile la versión `aarch64` dentro de un entorno **Debian Bullseye (`glibc 2.31`)**, empaquete el artefacto instalable y lo publique en GitHub Releases sin interferir con el despliegue web existente.

#### Scenario: Tagged release publishes PortMaster artifact automatically

- **WHEN** se publica un tag de versión (`v*`) o se dispara manualmente `workflow_dispatch` en el workflow de release PortMaster
- **THEN** GitHub Actions compila el binario `aarch64`, ejecuta las pruebas unitarias, empaqueta el `.zip` de PortMaster y su `.sha256` y los adjunta como assets del GitHub Release correspondiente

#### Scenario: Web GitHub Pages deployment remains isolated and unaffected

- **WHEN** se integra el workflow `.github/workflows/release-portmaster.yml`
- **THEN** `.github/workflows/deploy.yml` permanece sin cambios y los pushes a `main` continúan desplegando la versión web de Local TV en GitHub Pages sin dependencias del toolchain nativo
