Name:           tessera-shell
Version:        0.1.1
Release:        1%{?dist}
Summary:        Tile-based start screen with live tiles (Metro-inspired)
License:        MIT AND OFL-1.1
URL:            https://github.com/systemdfan-0/tessera
Source0:        %{url}/archive/refs/tags/v%{version}.tar.gz#/tessera-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  ninja-build
BuildRequires:  gcc-c++
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  qt6-qtsvg-devel
BuildRequires:  qt6-qtshadertools-devel
BuildRequires:  qt6-qtwayland-devel
BuildRequires:  desktop-file-utils
# Опционально для плагина декораций tessera-decor (CMake пропускает его,
# если pkg-config не находит wayfire):
# BuildRequires:  pkgconfig(wayfire)
Requires:       qt6-qtdeclarative
Requires:       qt6-qtsvg
Requires:       qt6-qtmultimedia
Requires:       qt6-qtwayland
Requires:       hicolor-icon-theme
Recommends:     xdg-utils
Recommends:     layer-shell-qt
Recommends:     wayfire
Recommends:     xdg-desktop-portal-gtk
Recommends:     xdg-desktop-portal-wlr
Recommends:     lxqt-policykit
Recommends:     swayidle
Recommends:     swaylock
Recommends:     wlr-randr
Recommends:     udisks2
Suggests:       labwc
Suggests:       swaybg
Suggests:       grim
Suggests:       slurp
Suggests:       wl-clipboard
Suggests:       plymouth

%description
Tessera is a full-screen start screen for Linux desktops inspired by the Metro
design language: groups of resizable tiles, live tiles for clock, photos, music
and system load, and an all-apps view with instant search.

%prep
%autosetup -n tessera-%{version}

%build
%cmake -G Ninja -DCMAKE_BUILD_TYPE=Release
%cmake_build

%install
%cmake_install

%check
%ctest
desktop-file-validate %{buildroot}%{_datadir}/applications/io.github.systemdfan.Tessera.desktop

%files
%license LICENSE
%license %{_datadir}/licenses/tessera-shell/OFL-FiraSans.txt
%license %{_datadir}/licenses/tessera-shell/LICENSE.tessera-decor
%{_libdir}/wayfire/libtessera-decor.so
%{_datadir}/wayfire/metadata/tessera-decor.xml
%{_libdir}/wayfire/libtessera-snap.so
%{_datadir}/wayfire/metadata/tessera-snap.xml
%{_datadir}/fonts/tessera-shell/
%{_bindir}/tessera-shell
%{_datadir}/applications/io.github.systemdfan.Tessera.desktop
%{_datadir}/icons/hicolor/scalable/apps/io.github.systemdfan.Tessera.svg
%{_metainfodir}/io.github.systemdfan.Tessera.metainfo.xml
%{_bindir}/tessera-session
%{_bindir}/tessera-session-services
%{_bindir}/tessera-screenshot
%{_datadir}/wayland-sessions/tessera.desktop
%{_datadir}/xdg-desktop-portal/tessera-portals.conf
%{_datadir}/tessera-shell/
%{_datadir}/plymouth/themes/tessera/

%changelog
* Fri Dec 04 2026 systemdfan-0 <353041342+systemdfan-0@users.noreply.github.com> - 0.1.1-1
- Fix start on Qt 6.8, add smoke tests

* Fri Dec 04 2026 systemdfan-0 <353041342+systemdfan-0@users.noreply.github.com> - 0.1.0-1
- First release
