<!-- SPDX-FileCopyrightText: 2026 Modern KSTM contributors -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Security Policy

## Supported versions

| Version | Supported |
| ------- | --------- |
| 1.x     | Yes       |

## Security model

- Modern KSTM is a front-end for the system OpenSSH client. Authentication,
  encryption, host-key verification and port forwarding security are the
  responsibility of OpenSSH.
- The application **does not store passwords, passphrases, private keys or
  tokens**. It references identity files and delegates prompts to `ssh-agent`
  or, optionally, `ksshaskpass` via `SSH_ASKPASS`.
- The `ssh` command is executed without a shell, using an argument list.
  Profile inputs are validated to prevent values starting with `-` from being
  interpreted as options.
- The default bind address is `127.0.0.1`. The application never adds `-g`;
  opening a tunnel on a public interface requires an explicit user choice in
  the listen address field.
- Host-key checking follows OpenSSH defaults. The
  `StrictHostKeyChecking=accept-new` option is opt-in per profile; changed keys
  are still rejected.
- The `~/.config/kstm-modern/profiles.json` file is written atomically with
  mode `0600`.
- On Linux, child `ssh` processes receive `PR_SET_PDEATHSIG=SIGTERM` to avoid
  orphan tunnels if the application terminates abnormally.
- The Flatpak sandbox uses explicit permissions for `~/.ssh`, application
  configuration, autostart and the `ssh-agent` socket.

## Reporting vulnerabilities

Do not open a public issue for vulnerabilities. Send a private report to the
maintainers (for example, through GitHub's *Security Advisories* feature) with:

- Modern KSTM version, distribution and OpenSSH version;
- steps to reproduce;
- expected impact;
- possible fix, if any.

You will receive an acknowledgment within 72 hours. Please wait for a fix to
be published before disclosing the issue publicly.
