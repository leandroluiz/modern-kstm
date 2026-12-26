<!-- SPDX-FileCopyrightText: 2026 Modern KSTM contributors -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Architecture

## Overview

Modern KSTM separates the testable core (with no UI dependency) from the
interface layer:

```text
src/domain/   Profile, Tunnel, ConnectionState, validation
src/ssh/      buildSshCommand, SshProcess, QProcessSshProcess,
              Scheduler, ConnectionController, ProfileManager
src/config/   ProfileStore (JSON v1), LegacyImporter (KSTM/gSTM)
src/app/      AutostartManager, main.cpp (CLI, D-Bus, KConfig)
src/ui/       MainWindow, ProfileDialog, TunnelDialog, stateutils
```

`kstm-core` contains the domain, SSH and configuration code and depends only on
Qt Core and Qt Network. `kstm-ui` adds Qt Widgets and KDE Frameworks 6
(`KConfigCore`, `KCoreAddons`, `KDBusAddons`, `KI18n`, `KNotifications`,
`KStatusNotifierItem`, `KWidgetsAddons`). The UI layer supports KConfig 6.31
and newer; calls that changed in KConfig 6.33 are isolated in the
`syncConfigGroup()` compatibility helper in `src/ui/mainwindow.cpp`. The `kstm`
executable only wires the dependencies together and starts the application.

## Domain

- `Tunnel`: `id`, `name`, `type` (`local`, `remote`, `dynamic`), `bindAddress`,
  `listenPort`, `remoteHost`, `remotePort`, `enabled`.
- `Profile`: `id`, `name`, `host`, `port` (0 = SSH default), `user`,
  `identityFile`, `askpass`, `acceptNewHostKeys`, `autoConnect`, `autoRestart`,
  `maxRestarts` and a list of tunnels.
- `validateProfile`/`validateTunnel` reject empty names, invalid hosts, options
  disguised as values (`-...`), ports outside 1–65535, empty bind addresses,
  enabled tunnels without a listen port and similar issues. An empty tunnel
  list produces a warning (not an error), and `0.0.0.0`/`*` as bind address
  produces an exposure warning.

## SSH command

`buildSshCommand(profile, askpassPath)` returns the program, arguments and
environment:

```text
ssh -N -T \
    -o ExitOnForwardFailure=yes \
    -o ConnectTimeout=10 \
    -o ServerAliveInterval=30 \
    -o ServerAliveCountMax=3 \
    [-o StrictHostKeyChecking=accept-new] \
    [-o NumberOfPasswordPrompts=1 | -o BatchMode=yes] \
    [-p port] [-l user] [-i identity] \
    -L bind:port:destination:port ... \
    -R bind:port:destination:port ... \
    -D bind:port ... \
    host
```

- `SSH_ASKPASS` and `SSH_ASKPASS_REQUIRE=force` are set only when the profile
  allows askpass and a `ksshaskpass` executable was found. In that case,
  `NumberOfPasswordPrompts=1` is used; otherwise, `BatchMode=yes` is used.
- IPv6 hosts are formatted as `[address]`.
- The destination is always the last argument.
- `-g` is never added.

## Process supervision

`SshProcess` is the abstract process interface; `QProcessSshProcess` uses
`QProcess` with null stdin and separate channels, forwards stderr incrementally
and sets `PR_SET_PDEATHSIG=SIGTERM` on Linux. An injectable `Scheduler`
(`QtScheduler` in production, `FakeScheduler` in tests) schedules timeouts and
reconnections.

`ConnectionController` implements the state machine:

```text
Disconnected --start--> Connecting --started--> Connected
Connected/Connecting --unexpected exit--> Restarting --timer--> Connecting
any active state --disconnect--> Stopping --finished--> Disconnected
permanent failure / failedToStart --> Error
```

- `autoRestart` retries up to `maxRestarts` times with exponential delay
  starting at `baseRestartDelayMs` (1000 ms), capped at `maxRestartDelayMs`
  (60000 ms).
- `failure` is emitted only when entering the permanent `Error` state.
- `disconnect()` during `Restarting` cancels the timer; during `Stopping`, it
  schedules `kill()` after `stopTimeoutMs` (5000 ms).
- A manual `start()` resets the attempt counter; `failedToStart` does not retry.
- The destructor stops and kills the process so orphan tunnels are not left
  behind.

`ProfileManager` maintains the profile catalog, creates one
`ConnectionController` per profile on demand, blocks editing/removal of active
profiles, persists changes through `ProfileStore` and propagates signals with
the profile ID.

## Persistence and import

- `ProfileStore` reads and writes JSON with `"version": 1` and a `"profiles"`
  array. Missing fields use defaults; missing IDs receive a UUID v4.
  Non-existent files load as an empty list. An unknown version or invalid JSON
  returns an error. Writes use `QSaveFile` and mode `0600`.
- `LegacyImporter` recognizes KSTM XML and gSTM `.gstm` files. For KSTM,
  `allowRemote=true` on a local tunnel becomes bind address `0.0.0.0`. For gSTM,
  `preset=1` clears port/user/identity and uses the host as an SSH alias; a
  missing `maxrestarts` becomes 3.
- Imports through `ProfileManager::importProfiles` generate new IDs and rename
  duplicates with the suffix ` (2)`, ` (3)`...

## Interface and lifecycle

- `MainWindow` uses `KStatusNotifierItem` for the tray and context menu with
  per-profile actions, `KNotification` for failures and `KSharedConfig` for
  preferences (`CloseToTray`, `ShowNotifications`, `Geometry`).
- Closing the window hides it in the tray when `CloseToTray` is enabled.
  **Quit** sets `m_quitting`, saves the geometry, calls
  `ProfileManager::shutdown()` and exits the event loop.
- `main.cpp` creates `KDBusService(Unique | NoExitOnFailure)`, processes CLI
  options and forwards new invocations to the existing instance. `--minimized`
  keeps the window hidden; without it, the window is shown. The interface is
  English-only: `main.cpp` configures Qt and KI18n for English and no gettext
  catalogs are installed.
- The application icon is embedded as a Qt resource in `kstm-ui`. Because the
  library is static, `appIcon()` initializes the resource explicitly so the
  linker keeps the resource object and the window, tray and menu icons are not
  empty.
- `AutostartManager` writes/removes the autostart desktop file with
  `Exec=<path> --minimized`.
