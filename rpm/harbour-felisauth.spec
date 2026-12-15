Name:       harbour-felisauth
Summary:    TOTP 2FA authenticator for Sailfish OS
Version: 1.0.1
Release:    0.1
Group:      Qt/Qt
License:    GPL-3.0-only AND ISC AND MIT
URL:        https://github.com/MiPal666/FelisAuth
Source0:    %{name}-%{version}.tar.bz2

# sailfishsilica + the QtMultimedia QML import behind the camera viewfinder.
# Deliberately no Requires for sailfish-components-pickers-qt5 or
# qt5-plugin-sqldriver-sqlite: the Harbour validator rejects both package
# names (allowed list does not contain them), and both are base-image
# packages — sailfish-browser/jolla-contacts pull in the pickers, lipstick/
# jolla-notes the SQLite driver — so they are always present anyway.
Requires:   sailfishsecretsdaemon
Requires:   sailfishsilica-qt5
Requires:   qt5-qtdeclarative-import-multimedia

BuildRequires: pkgconfig(sailfishsecrets)
BuildRequires: pkgconfig(sailfishapp) >= 1.0.2
BuildRequires: pkgconfig(Qt5Core)
BuildRequires: pkgconfig(Qt5Gui)
BuildRequires: pkgconfig(Qt5Qml)
BuildRequires: pkgconfig(Qt5Quick)
BuildRequires: pkgconfig(Qt5Sql)
BuildRequires: pkgconfig(Qt5Multimedia)
BuildRequires: pkgconfig(Qt5DBus)
BuildRequires: pkgconfig(openssl)
BuildRequires: desktop-file-utils

%description
A native TOTP (RFC 6238) authenticator for Sailfish OS: local-first account
storage, live codes with a countdown, clipboard copy and otpauth:// import.
The multitasking cover does not display account data. No cloud, no tracking.

%prep
%setup -q -n %{name}-%{version}

%build
# Build the vendored libsodium source archive, without network.
echo '648073d4c7dc1b174e8aab32b40ae35a2136ef0b6b4ac69f627bd1f84feb4138  third_party/libsodium-1.0.22-stable.tar.gz' | sha256sum -c -
mkdir -p third_party/libsodium-rpm
tar -xzf third_party/libsodium-1.0.22-stable.tar.gz -C third_party/libsodium-rpm --strip-components=1
cp third_party/libsodium-rpm/LICENSE LICENSE.libsodium
(cd third_party/libsodium-rpm && ./configure --disable-shared --enable-static --with-pic && make -j2)
# Report the actual RPM version and release on the About page.
export APP_VERSION=%{version}-%{release}
%qmake5 harbour-felisauth.pro
%make_build

%install
rm -rf %{buildroot}
%qmake5_install
# Installed QML and artwork are public application resources, not vault data.
# qmake can preserve a restrictive source mode (observed 0600 on the PNG).
find %{buildroot}%{_datadir}/harbour-felisauth -type d -exec chmod 0755 {} +
find %{buildroot}%{_datadir}/harbour-felisauth -type f -exec chmod 0644 {} +
chmod 0644 %{buildroot}%{_datadir}/applications/harbour-felisauth.desktop
chmod 0644 %{buildroot}%{_datadir}/icons/hicolor/*/apps/harbour-felisauth.png
# The SDK invokes qmake with QMAKE_STRIP=: (no-op), and the build system's
# brp-strip only runs `strip -g`, which keeps .symtab — so the shipped binary
# still reads "not stripped" to file(1) and the Harbour validator. Full-strip
# it here instead.
%{__strip} %{buildroot}%{_bindir}/harbour-felisauth

%files
%license LICENSE
%license LICENSE.libsodium
%license LICENSE.qrcode
%defattr(-,root,root,-)
%{_bindir}/harbour-felisauth
%{_datadir}/harbour-felisauth
%{_datadir}/applications/harbour-felisauth.desktop
%{_datadir}/icons/hicolor/*/apps/harbour-felisauth.png
