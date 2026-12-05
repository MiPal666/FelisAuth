/*
 * Application entry point.
 *
 * Uses the explicit SailfishApp pattern (not SailfishApp::main()) so the C++
 * back ends — TOTP, SQLite database, account model, clipboard and importer —
 * can be handed to QML as context properties before the view is shown.
 */

#ifdef QT_QML_DEBUG
#include <QtQuick>
#endif

#include <sailfishapp.h>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickView>
#include <QScopedPointer>
#include <QTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include "../tests/vaultselftest.h"
#include "../security/vaultkeystore.h"

#include "totp.h"
#include "database.h"
#include "accountmodel.h"
#include "accountfilter.h"
#include "clipboardhelper.h"
#include "importer.h"
#include "qrfilter.h"
#include "settings.h"
#include "backup.h"

int main(int argc, char *argv[])
{
    // Run synthetic crypto tests before opening logs, the UI or any database.
    if (argc == 2 && std::strcmp(argv[1], "--crypto-self-test") == 0)
        return vaultSelfTest();

    ::umask(0077);

    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    QScopedPointer<QQuickView> view(SailfishApp::createView());

    Database db;
    if (!db.initialize()) {
        qWarning() << "Failed to initialize private vault directory";
        return 1;
    }

    // Remove only the two obsolete app-owned diagnostic files, after acquiring the vault lock.
    const QString oldLog = QDir::homePath() + QStringLiteral("/.local/share/harbour.felisauth/harbour-felisauth/felisauth.log");
    QFile::remove(oldLog);
    QFile::remove(oldLog + QStringLiteral(".1"));

    AccountModel model(&db);
    ClipboardHelper clipboard;
    Importer importer(&db);

    Totp totp;
    QrFilter qrFilter;
    Settings settings;
    AccountFilter accountFilter;
    accountFilter.setSourceModel(&model);
    accountFilter.setSortMode(settings.sortMode());
    QObject::connect(&settings, &Settings::sortModeChanged,
                     &accountFilter, &AccountFilter::setSortMode);

    Backup backup;
    backup.setAccountModel(&model);

    VaultKeyStore vaultKeyStore(&db);
    vaultKeyStore.setLockSeconds(settings.lockSeconds());
    QObject::connect(&settings, &Settings::lockSecondsChanged,
                     &vaultKeyStore, &VaultKeyStore::setLockSeconds);
    QObject::connect(&db, &Database::availabilityChanged, &clipboard, [&]() {
        clipboard.setEnabled(db.isOpen());
    });
    QObject::connect(&vaultKeyStore, &VaultKeyStore::clipboardClearRequested,
                     &clipboard, &ClipboardHelper::clearCopied);
    QObject::connect(&vaultKeyStore, &VaultKeyStore::aboutToLock, &clipboard, [&]() {
        clipboard.setEnabled(false);
        accountFilter.setFilterText(QString());
        qrFilter.cancel();
    });
    QObject::connect(app.data(), &QGuiApplication::aboutToQuit, &vaultKeyStore, [&]() {
        clipboard.setEnabled(false);
        clipboard.clearCopied();
        qrFilter.cancel();
        db.lock();
    });
    QQmlContext *context = view->rootContext();
    context->setContextProperty("vaultKeyStore", &vaultKeyStore);
    context->setContextProperty("totp", &totp);
    context->setContextProperty("accountModel", &model);
    context->setContextProperty("filteredAccountModel", &accountFilter);
    context->setContextProperty("database", &db);
    context->setContextProperty("clipboardHelper", &clipboard);
    context->setContextProperty("importer", &importer);
    context->setContextProperty("qrFilter", &qrFilter);
    context->setContextProperty("settings", &settings);
    context->setContextProperty("backup", &backup);
    // Build version for the About page (APP_VERSION comes from the .pro,
    // which gets it from the RPM build environment).
    context->setContextProperty("appVersion", QStringLiteral(APP_VERSION));

    view->setSource(SailfishApp::pathTo("qml/harbour-felisauth.qml"));

    // QQuickView shows an empty (white) window if the root component fails to
    // load and, unlike QQmlApplicationEngine, does not report the errors
    // itself — so print them here or the failure is invisible in the logs.
    if (view->status() == QQuickView::Error) {
        const QList<QQmlError> errors = view->errors();
        for (int i = 0; i < errors.count(); ++i)
            qWarning() << errors.at(i).toString();
        qWarning() << "Failed to load" << view->source();
    }

    view->showFullScreen();

    return app->exec();
}
