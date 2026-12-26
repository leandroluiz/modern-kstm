#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Modern KSTM contributors
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail

# Builds a minimal root filesystem with the runtime dependencies of the
# application and scans its RPM package database for known vulnerabilities
# with Grype. The Fedora release used here is only the CI build environment;
# the application itself targets KDE Plasma 6.7.5+ on any Linux distribution.
ROOTFS="${1:-/tmp/kstm-runtime-rootfs}"
OUTPUT="${2:-grype-deps.sarif}"
RELEASEVER="${FEDORA_RELEASE:-44}"

rm -rf "$ROOTFS"
mkdir -p "$ROOTFS"

dnf install -y \
    --installroot="$ROOTFS" \
    --use-host-config \
    --releasever="$RELEASEVER" \
    --setopt=install_weak_deps=False \
    --setopt=tsflags=nodocs \
    --nogpgcheck \
    glibc \
    qt6-qtbase \
    qt6-qtsvg \
    kf6-kconfig \
    kf6-kcoreaddons \
    kf6-kdbusaddons \
    kf6-ki18n \
    kf6-knotifications \
    kf6-kstatusnotifieritem \
    kf6-kwidgetsaddons \
    hicolor-icon-theme \
    openssh-clients >/dev/null

grype "dir:$ROOTFS" \
    --output sarif \
    --file "$OUTPUT" \
    --only-fixed \
    --fail-on high \
    --quiet
