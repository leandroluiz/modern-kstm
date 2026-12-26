# SPDX-FileCopyrightText: 2026 Modern KSTM contributors
# SPDX-License-Identifier: GPL-3.0-or-later

Name:           kstm-modern
Version:        1.0.2
Release:        1%{?dist}
Summary:        KDE SSH tunnel manager powered by OpenSSH

License:        GPL-3.0-or-later
URL:            https://github.com/leandroluiz/modern-kstm
# Source archive generated locally from the git tag with `git archive`.
# Release assets publish only binaries, the RPM and the Flatpak bundle.
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake >= 3.24
BuildRequires:  ninja-build
BuildRequires:  gcc-c++
BuildRequires:  desktop-file-utils
BuildRequires:  appstream
BuildRequires:  qt6-qtbase-devel
BuildRequires:  kf6-kconfig-devel
BuildRequires:  kf6-kcoreaddons-devel
BuildRequires:  kf6-kdbusaddons-devel
BuildRequires:  kf6-ki18n-devel
BuildRequires:  kf6-knotifications-devel
BuildRequires:  kf6-kstatusnotifieritem-devel
BuildRequires:  kf6-kwidgetsaddons-devel

Requires:       openssh-clients
Requires:       qt6-qtsvg
Requires:       hicolor-icon-theme
Recommends:     ksshaskpass

%description
Modern KSTM is a KDE application for creating, organizing and supervising SSH
port-forwarding tunnels using the system OpenSSH client. It targets KDE Plasma
6.7.5 or newer and is not tied to a specific Linux distribution.

It supports local (-L), remote (-R) and dynamic SOCKS5 (-D) forwarding,
multiple profiles, automatic reconnection with backoff, system tray
integration, desktop notifications, a single-instance D-Bus interface, CLI
control and import of legacy KSTM and gSTM configurations. Passwords are never
stored; OpenSSH uses keys, ssh-agent or optionally ksshaskpass.

%prep
%autosetup

%build
%cmake -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DKSTM_BUILD_TESTS=OFF \
    -DKSTM_BUILD_INTEGRATION_TESTS=OFF
%cmake_build

%install
%cmake_install

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/io.github.kstm.Kstm.desktop
appstreamcli validate --no-net %{buildroot}%{_datadir}/metainfo/io.github.kstm.Kstm.metainfo.xml

%files
%license LICENSE
%doc README.md CHANGELOG.md SECURITY.md
%{_bindir}/kstm
%{_datadir}/applications/io.github.kstm.Kstm.desktop
%{_datadir}/metainfo/io.github.kstm.Kstm.metainfo.xml
%{_datadir}/icons/hicolor/scalable/apps/io.github.kstm.Kstm.svg

%changelog
* Sat Dec 26 2026 Modern KSTM contributors <kstm-modern@localhost> - 1.0.2-1
- Fix the embedded application and tray icon and make the interface English-only.

* Sat Dec 26 2026 Modern KSTM contributors <kstm-modern@localhost> - 1.0.1-1
- Fix runtime compatibility with KConfig 6.31.

* Sat Dec 26 2026 Modern KSTM contributors <kstm-modern@localhost> - 1.0.0-1
- Initial release.
