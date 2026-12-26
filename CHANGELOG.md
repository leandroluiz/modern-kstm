<!-- SPDX-FileCopyrightText: 2026 Modern KSTM contributors -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/)
and this project adheres to [Semantic Versioning](https://semver.org/).

## [1.0.2] - 2026-12-26

### Fixed

- Fixed the embedded application icon resource so the window, menu and system
  tray icons render correctly instead of appearing blank or white.

### Changed

- Made the user interface and desktop/AppStream metadata English-only,
  removed the Brazilian Portuguese translation catalog and forced English
  locale settings regardless of the system locale.

## [1.0.1] - 2026-12-26

### Changed

- Renamed the application and release title to Modern KSTM.
- Translated the main documentation to English while keeping the Brazilian
  Portuguese interface translation.

### Fixed

- Replaced the KConfig 6.33-only `syncNow()` call with the compatible `sync()`
  API so the RPM also runs with KConfig 6.31.

## [1.0.0] - 2026-12-26

### Added

- First stable release of Modern KSTM, with declared support for KDE Plasma
  6.7.5 or newer and no focus on a specific distribution.
- Profile and tunnel model with validation and support for `-L`, `-R` and `-D`.
- Versioned JSON storage (`schema v1`) with atomic writes and mode `0600`.
- Importers for legacy KSTM and gSTM configurations.
- Secure OpenSSH command generation with keepalive,
  `ExitOnForwardFailure=yes`, timeout and optional `ksshaskpass` support.
- Process supervision with a state machine, stderr capture, graceful stop with
  timeout and automatic reconnection with exponential backoff.
- Profile manager that blocks editing/removal of active profiles and
  auto-connects profiles marked for it.
- Qt 6 Widgets / KDE Frameworks 6 interface with profile list, details, command
  preview, tunnel table, log, profile/tunnel editor, system tray, notifications,
  single-instance behavior and CLI.
- Autostart via desktop file and preferences via KConfig.
- Brazilian Portuguese translation.
- QTest unit tests and integration tests with a local `sshd` covering local,
  remote and SOCKS5 tunnels.
- RPM packaging (spec for RPM-based systems) and Flatpak bundle.
- Desktop, AppStream and SVG icon metadata.
- GitHub Actions CI using a Fedora 44 container only as a build environment.
- Security pipeline with CodeQL, `clang-tidy`, `cppcheck`, `flawfinder`, Trivy
  (repository secrets and misconfigurations), Grype (runtime dependency
  vulnerabilities), Dependency Review and Dependabot.
- Release containing only the packaged binary (`.tar.gz`), RPM and Flatpak.
- Architecture, security, contribution and REUSE compliance documentation.
