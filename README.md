<!-- SPDX-FileCopyrightText: 2026 Modern KSTM contributors -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Modern KSTM

![CI](https://github.com/leandroluiz/modern-kstm/actions/workflows/ci.yml/badge.svg)

KDE SSH tunnel manager written in C++20 with Qt 6 Widgets and KDE Frameworks 6.
It targets **KDE Plasma 6.7.5 or newer** and is not tied to a specific Linux
distribution. It is a modern rewrite inspired by the original KSTM and gSTM,
using the system `ssh` client (OpenSSH) for every connection.

## Features

- Connection profiles with local (`-L`), remote (`-R`) and dynamic SOCKS5
  (`-D`) tunnels.
- Default bind address `127.0.0.1`; it never implicitly adds `-g`.
- `ssh` process started with `-N -T`, `ExitOnForwardFailure=yes`,
  `ConnectTimeout=10` and keepalive (`ServerAliveInterval=30`,
  `ServerAliveCountMax=3`).
- Supervision with a state machine
  (`Disconnected`, `Connecting`, `Connected`, `Restarting`, `Stopping`,
  `Error`), stderr captured in the log and automatic reconnection with
  exponential backoff (1 s up to 60 s, with a per-profile limit).
- Graceful shutdown with `SIGTERM` and `SIGKILL` after a timeout; on Linux,
  child processes receive `PR_SET_PDEATHSIG` to avoid orphan processes.
- **No password is stored.** Authentication uses keys, `ssh-agent`,
  `~/.ssh/config` and, optionally, `ksshaskpass` via `SSH_ASKPASS`.
- Versioned JSON profiles (`schema v1`) stored in
  `~/.config/kstm-modern/profiles.json`, with atomic writes (`QSaveFile`) and
  mode `0600`.
- Import of legacy KSTM (`*.xml`/`*.gstm`) and gSTM
  (`~/.config/gSTM/*.gstm`) configurations.
- Main window with profile list, details, tunnels, SSH command preview and log;
  profile and tunnel editors with validation.
- System tray (`KStatusNotifierItem`), notifications (`KNotification`),
  single-instance D-Bus activation (`KDBusService`), close-to-tray behavior and
  **Quit** stops all tunnels.
- CLI: `--connect <profile>`, `--disconnect <profile>`, `--minimized`.
- Preferences via KConfig (`~/.config/kstmrc`) and autostart
  (`~/.config/autostart/<app-id>.desktop`).
- Interface translated into Brazilian Portuguese (`pt_BR`).
- GPL-3.0-or-later license, REUSE compliance and credits to the original
  authors.

## Security

- `ssh` is always started with an argument list (`QProcess`), without a shell
  or command interpolation.
- Hosts, users, ports, names and destinations are validated before generating
  the command; values starting with `-` are rejected.
- OpenSSH's default host-key checking behavior is preserved.
  `StrictHostKeyChecking=accept-new` is opt-in per profile; changed host keys
  are still rejected.
- When `ksshaskpass` is unavailable or disabled for the profile, the command
  uses `BatchMode=yes` to avoid hanging interactive prompts.
- The profile file contains no passwords or private keys; key paths are only
  references for OpenSSH.
- The security pipeline (`.github/workflows/security.yml`) runs:
  - **CodeQL** with `security-extended` queries;
  - **clang-tidy**, **cppcheck** and **flawfinder** for static analysis;
  - **Trivy** for secrets, misconfigurations and repository vulnerabilities,
    and **Grype** for known vulnerabilities in runtime dependencies (RPM
    packages);
  - **Dependency Review** on pull requests and **Dependabot** to keep GitHub
    Actions up to date.
  SARIF results are uploaded to GitHub code scanning.
- See [`SECURITY.md`](SECURITY.md) for the threat model and how to report
  vulnerabilities.

## Requirements and build

Requires **KDE Plasma 6.7.5 or newer**, with Qt 6 Widgets, KDE Frameworks 6
(`KConfigCore` 6.31 or newer, `KCoreAddons`, `KDBusAddons`, `KI18n`,
`KNotifications`, `KStatusNotifierItem`, `KWidgetsAddons`), the OpenSSH client
and D-Bus. Release binaries are built against newer KDE Frameworks headers but
avoid APIs introduced after KConfig 6.31 so they remain compatible with KDE
Plasma 6.7.5 systems. Any Linux distribution providing these libraries can
build and run the application.

Build dependencies: CMake 3.24+, Ninja, a C++20 compiler, Gettext, Qt 6 Base,
the KDE Frameworks 6 modules listed above and the OpenSSH client. Integration
tests additionally require `sshd` and `ssh-keygen`.

Example installation on Fedora-based systems (used as the CI container
environment; use the equivalent packages for your distribution):

```bash
sudo dnf install cmake ninja-build gcc-c++ gettext \
  qt6-qtbase-devel \
  kf6-kconfig-devel kf6-kcoreaddons-devel kf6-kdbusaddons-devel \
  kf6-ki18n-devel kf6-knotifications-devel \
  kf6-kstatusnotifieritem-devel kf6-kwidgetsaddons-devel \
  openssh-clients openssh-server \
  desktop-file-utils appstream reuse clang-tools-extra
```

Build and test:

```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Run:

```bash
./build/debug/kstm
```

The release build uses `cmake --preset release` and
`cmake --build --preset release`. The `sanitize` preset enables
AddressSanitizer and UndefinedBehaviorSanitizer.

## Usage

### Graphical interface

1. Create a profile from **File → New Profile...** or import a legacy file.
2. Enter the host, port and user (leave blank to use `~/.ssh/config`).
3. Add tunnels in the **Tunnels** tab; the type can be Local (`-L`), Remote
   (`-R`) or SOCKS (`-D`).
4. Connect from the toolbar button, the menu or the system tray.
5. Close the window to keep tunnels running in the tray. Use
   **File → Quit** to stop the application and all tunnels.

### Command line

```bash
kstm                            # open the window
kstm --minimized                # start hidden in the tray
kstm --connect "Server"         # connect the profile by name
kstm --disconnect "Server"      # disconnect the profile by name
kstm --connect "Server" --minimized
```

If Modern KSTM is already running, a new invocation is forwarded to the
existing instance over D-Bus (`KDBusService::Unique`). The profile name can be
the display name (case-insensitive) or the profile ID.

### Import

- **File → Import legacy configuration...** accepts KSTM XML files and gSTM
  `*.gstm` files.
- **File → Import gSTM folder...** imports every `*.gstm` file from a folder,
  with `~/.config/gSTM` as the initial suggestion.

Imported profiles with duplicate names are renamed automatically
(`Name (2)`, `Name (3)`...) and receive new IDs. Disabled tunnels are preserved
as disabled, and an explicit bind address from the legacy file is kept.

## Profile format

File: `~/.config/kstm-modern/profiles.json` (mode `0600`).

```json
{
  "version": 1,
  "profiles": [
    {
      "id": "9d6f0a4c-0d5e-4f1f-9a7e-2f3d4c5b6a71",
      "name": "Production server",
      "host": "prod.example.com",
      "port": 22,
      "user": "alice",
      "identityFile": "~/.ssh/id_ed25519",
      "askpass": true,
      "acceptNewHostKeys": false,
      "autoConnect": false,
      "autoRestart": true,
      "maxRestarts": 3,
      "tunnels": [
        {
          "id": "fe4d3b2a-1111-4222-8333-944455556666",
          "name": "Local PostgreSQL",
          "type": "local",
          "bindAddress": "127.0.0.1",
          "listenPort": 15432,
          "remoteHost": "localhost",
          "remotePort": 5432,
          "enabled": true
        }
      ]
    }
  ]
}
```

Tunnel types: `local`, `remote` and `dynamic`. Detailed documentation of the
schema and generated SSH command is in
[`docs/architecture.md`](docs/architecture.md).

## Packaging

- **RPM:** `packaging/kstm-modern.spec`, a reference spec for RPM-based systems
  (such as Fedora). Generate the source tarball locally with `git archive` and
  run `rpmbuild -ba packaging/kstm-modern.spec`; release assets publish only
  the packaged binaries.
- **Flatpak:** `packaging/flatpak/io.github.kstm.Kstm.yaml`, for use with
  `flatpak-builder` and the `org.kde.Platform//6.12` runtime.
- **Configurable App ID:** the default is `io.github.kstm.Kstm`; it can be
  changed at configure time with `-DKSTM_APP_ID=your.id.App`. The desktop file,
  metainfo, installed icon, autostart file and D-Bus service names follow this
  value.
- **Metadata:** desktop entry in `data/kstm.desktop.in`, AppStream in
  `data/kstm.metainfo.xml.in` and SVG icon in `icons/kstm.svg`.

## Tests

- `tests/unit/`: QTest suites for domain/validation, command builder, JSON
  storage, KSTM/gSTM importers, `ConnectionController` (fake process and
  scheduler), `ProfileManager`, autostart and UI dialogs.
- `tests/integration/test_sshd_integration.cpp`: starts a temporary local
  `sshd` on 127.0.0.1 with a disposable key and validates real `-L`, `-R` and
  `-D` tunnels (including a SOCKS5 handshake), as well as process termination on
  disconnect. Requires `sshd` and `ssh-keygen`; enabled with
  `-DKSTM_BUILD_INTEGRATION_TESTS=ON` (enabled in the `debug` preset).
- GitHub Actions CI runs in a `fedora:44` container (used only as a reproducible
  build environment, without restricting the supported distributions): build,
  unit and integration tests, desktop/AppStream validation, `clang-format`,
  `reuse lint` and security checks.
- Releases publish only the packaged binary (`.tar.gz`), the RPM and the
  Flatpak bundle.

## Project structure

```text
src/
  app/        application entry point, CLI, autostart
  config/     ProfileStore (JSON v1) and legacy importers
  domain/     Profile, Tunnel, validation and states
  ssh/        command builder, process, scheduler, controller and manager
  ui/         main window, dialogs, tray and notifications
data/         desktop entry and AppStream templates
icons/        SVG icon
po/           translations (pt_BR)
tests/        unit tests and sshd integration tests
packaging/    RPM spec and Flatpak manifest
scripts/      build and security scan helper scripts
docs/         architecture and technical details
```

## Credits and license

Modern KSTM is free software licensed under **GPL-3.0-or-later**. See
[`LICENSE`](LICENSE).

Inspired by and based on the ideas of the original projects:

- **KSTM** — Copyright (C) 2009 Adrià Julià i Juanola.
- **gSTM (Gnome SSH Tunnel Manager)** — Mark Smulders, John Spray, Dallen
  Wilson and contributors.

This is a new implementation; no source code from the legacy projects was
copied. Credits are kept in the About dialog and project documents.
