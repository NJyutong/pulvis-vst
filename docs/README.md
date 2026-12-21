# Pulvis plugin documentation

The user guides are available in [English](../README.md), [简体中文](../README.zh-CN.md) and [Русский](../README.ru.md).

## Licensing

- [Audit and outstanding questions](licensing/AUDIT.md)
- [Certificate format and trust configuration](licensing/LICENSE_FORMAT.md)
- [Offline issuer](../tools/license-issuer/README.md)

## Development

- [Build, verification and distribution](BUILD-AND-TEST.md) covers Windows and macOS dependencies, host checks, signing and installer packaging.
- [Backend review](BACKEND-REVIEW.md) records the reproduced issues, fixes, measured results and limits of the current release.
- [Project overview](PROJECT-OVERVIEW.md) maps the three plugins to their source files.
- [Architecture](ARCHITECTURE.md) covers MIDI, state formats, audio processing and runtime ownership.
- [Control mapping](CONTROL-MAPPING.md) records parameter IDs, default values and Csound channels.
- [Editor design](UI-RESTORE.md) covers panel layout, languages and gestures.
- [Sources and notices](../SOURCES.md) identifies the original modules and the licenses distributed with each plugin.

Logs, historical installers, previous DAW projects and large test fixtures stay in the local workspace. Use the commands in the build guide to generate fresh evidence for a new build.
