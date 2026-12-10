Name:       ru.arpolend.catan
Summary:    Settlers of Catan for Aurora OS
Version:    1.0.0
Release:    7
License:    GPL-3.0-only
URL:        https://github.com/KaperD/HSE-C-Project--Settlers-of-Catan
Source0:    %{name}-%{version}.tar.bz2

BuildRequires: pkgconfig(auroraapp)
BuildRequires: pkgconfig(Qt5Core)
BuildRequires: pkgconfig(Qt5Gui)
BuildRequires: pkgconfig(Qt5Qml)
BuildRequires: pkgconfig(Qt5Quick)
BuildRequires: pkgconfig(Qt5Concurrent)
Requires: aurora-controls

%description
A local multiplayer adaptation of Settlers of Catan for Aurora OS.

%prep
%autosetup

%build
%qmake5
%make_build

%install
%make_install
chmod 644 %{buildroot}%{_datadir}/applications/%{name}.desktop
find %{buildroot}%{_datadir}/%{name}/qml -type f -exec chmod 644 {} +
find %{buildroot}%{_datadir}/icons -type f -exec chmod 644 {} +

%files
%{_bindir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/%{name}/qml
%{_datadir}/icons/hicolor/86x86/apps/%{name}.png
%{_datadir}/icons/hicolor/108x108/apps/%{name}.png
%{_datadir}/icons/hicolor/128x128/apps/%{name}.png
%{_datadir}/icons/hicolor/172x172/apps/%{name}.png
