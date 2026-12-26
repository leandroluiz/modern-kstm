<!-- SPDX-FileCopyrightText: 2026 Modern KSTM contributors -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Contributing to Modern KSTM

Thank you for your interest! Contributions are welcome.

## License and credits

By submitting a contribution, you agree to license it under
**GPL-3.0-or-later**. Every new file must contain an SPDX header
(`SPDX-FileCopyrightText` and `SPDX-License-Identifier`) or be covered by
`REUSE.toml`. Run `reuse lint` before opening a pull request.

Do not copy code from the legacy KSTM or gSTM projects. Use them only as a
reference for behavior and file format.

## Development workflow

1. Describe the problem or feature in an issue.
2. Write or update tests first (TDD is expected for domain, command builder,
   config, importers and process supervision).
3. Implement the smallest change that makes the tests pass.
4. Run the build, tests and style checks locally:

```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
find src tests -type f \( -name '*.cpp' -o -name '*.h' \) \
  -print0 | xargs -0 clang-format --dry-run --Werror
reuse lint
```

To reproduce the pipeline security checks:

```bash
run-clang-tidy -p build/debug -quiet -header-filter="^${PWD}/src/" "${PWD}/src"
cppcheck --enable=warning,performance,portability --std=c++20 \
  --inline-suppr --suppress=missingIncludeSystem --suppress=unknownMacro \
  --error-exitcode=1 -I src src
flawfinder --minlevel=4 --error-level=4 --quiet src
trivy fs --scanners vuln,secret,misconfig --severity HIGH,CRITICAL \
  --ignore-unfixed --exit-code 1 .
bash scripts/security/scan-runtime-deps.sh /tmp/kstm-runtime-rootfs grype-deps.sarif
```

## Guidelines

- C++20, Qt 6 Widgets and KDE Frameworks 6; the target is KDE Plasma 6.7.5 or
  newer, without focusing on a specific distribution. Avoid unnecessary
  dependencies.
- Preserve runtime compatibility with KConfig 6.31 even when building against
  newer KDE Frameworks headers. In particular, do not use KConfig 6.33-only
  APIs such as `syncNow()`; use the compatibility helper in
  `src/ui/mainwindow.cpp`.
- Keep user-visible interface strings and desktop/AppStream metadata in
  English.
- Never run `ssh` through a shell; use argument lists.
- Do not store passwords, private keys or tokens.
- Keep the default bind address `127.0.0.1` and never add `-g` implicitly.
- Preserve OpenSSH's default host-key checking behavior.
- JSON schema changes require incrementing `version` and adding a
  migration/compatibility test.
- Update the documentation and `CHANGELOG.md` when user-visible behavior
  changes.

## Integration tests

Integration tests use the local `sshd` and temporary keys; they do not require
external network access or special privileges (in the container, `sshd` runs as
root with `UsePAM yes`). They are enabled with
`-DKSTM_BUILD_INTEGRATION_TESTS=ON` and live in `tests/integration/`.
