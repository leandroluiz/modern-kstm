#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 KSTM Modern contributors
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${CODEQL_BUILD_DIR:-${TMPDIR:-/tmp}/kstm-codeql-build}"

rm -rf "$BUILD_DIR"
cmake -S "$ROOT" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Debug \
    -DKSTM_BUILD_TESTS=OFF \
    -DKSTM_BUILD_INTEGRATION_TESTS=OFF
cmake --build "$BUILD_DIR" -j"$(nproc)"
