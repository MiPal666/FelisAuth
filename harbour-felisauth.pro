# harbour-felisauth.pro

TARGET = harbour-felisauth
CONFIG += sailfishapp c++11
# Qt 5.6's relocation requirements call for PIC; link the executable as PIE.
QMAKE_CXXFLAGS += -fPIC -fstack-protector-strong
QMAKE_LFLAGS += -pie -Wl,-z,relro,-z,now,-z,noexecstack

# Version shown on the About page: the RPM build exports APP_VERSION (the
# sfdk/git-tag version) in %build, manual qmake runs may pass it as an
# argument, and anything else is a hand-built binary.
isEmpty(APP_VERSION): APP_VERSION = $$getenv(APP_VERSION)
isEmpty(APP_VERSION): APP_VERSION = dev
DEFINES += APP_VERSION=\\\"$$APP_VERSION\\\"

# make cannot tell that -DAPP_VERSION changed (compiler flags are invisible
# to it), so an incremental build would keep the previous version baked into
# the binary — it did, once. Bump main()'s timestamp so it recompiles with
# the current define; it is a single translation unit, so this costs a
# second at most.
_version_touch = $$system(touch $$PWD/src/harbour-felisauth.cpp)

QT += core gui qml quick sql multimedia dbus

# Encrypted backup: AES-256-GCM and PBKDF2 come from OpenSSL's libcrypto,
# which is on the Harbour allowed-library list.
LIBS += -lcrypto
CONFIG += link_pkgconfig
PKGCONFIG += sailfishapp sailfishsecrets
SOURCES += security/vaultkeystore.cpp
HEADERS += security/vaultkeystore.h security/pinattempts.h
# Use the same vendored libsodium source release as FelisNextPassw.
INCLUDEPATH += $$PWD/third_party/libsodium-rpm/src/libsodium/include
LIBS += $$PWD/third_party/libsodium-rpm/src/libsodium/.libs/libsodium.a -pthread
SOURCES += security/pincrypto.cpp security/vaultcrypto.cpp tests/vaultselftest.cpp
HEADERS += security/pincrypto.h security/vaultcrypto.h tests/vaultselftest.h

SOURCES += \
    src/harbour-felisauth.cpp \
    src/totp.cpp \
    src/accountmodel.cpp \
    src/accountfilter.cpp \
    src/database.cpp \
    src/clipboardhelper.cpp \
    src/importer.cpp \
    src/qrfilter.cpp \
    src/settings.cpp \
    src/backup.cpp

HEADERS += \
    src/totp.h \
    src/accountmodel.h \
    src/accountfilter.h \
    src/database.h \
    src/clipboardhelper.h \
    src/importer.h \
    src/qrfilter.h \
    src/settings.h \
    src/backup.h

# sailfishapp.prf installs the whole qml/ tree; this list exists so the IDE
# and qmake know about the files (and so OTHER_FILES below is complete).
QML_FILES = \
    qml/harbour-felisauth.qml \
    qml/cover/CoverPage.qml \
    qml/components/Toast.qml \
    qml/pages/MainPage.qml \
    qml/pages/AddAccountPage.qml \
    qml/pages/EditAccountPage.qml \
    qml/pages/ConfirmDeletePage.qml \
    qml/pages/ImportPage.qml \
    qml/pages/ScanPage.qml \
    qml/pages/SettingsPage.qml \
    qml/pages/PinSetupPage.qml \
    qml/pages/ChangePinPage.qml \
    qml/pages/BackupExportPage.qml \
    qml/pages/ResetVaultPage.qml \
    qml/pages/AccountQrPage.qml \
    qml/components/QrCode.js \
    qml/pages/AboutPage.qml

OTHER_FILES += \
    harbour-felisauth.desktop \
    rpm/harbour-felisauth.spec \
    qml/img/harbour-felisauth.png \
    tests/tst_totp.cpp \
    $$QML_FILES

# Names only, not paths: sailfishapp.prf expands each entry to
# icons/<size>/<TARGET>.png and installs it into icons/hicolor/<size>/apps.
SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172 256x256

# Translations
CONFIG += sailfishapp_i18n
TRANSLATIONS += translations/harbour-felisauth-cs_CZ.ts
TRANSLATION_SOURCES += qml src security
