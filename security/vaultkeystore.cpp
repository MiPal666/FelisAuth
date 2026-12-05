#include "vaultkeystore.h"
#include "pincrypto.h"
#include "vaultcrypto.h"
#include "../src/database.h"
#include <Secrets/secret.h>
#include <Secrets/storesecretrequest.h>
#include <Secrets/storedsecretrequest.h>
#include <QDateTime>
#include <QGuiApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QFile>
#include <algorithm>
#include <string>
#include <sodium.h>

using namespace Sailfish::Secrets;
namespace {
const QByteArray magic("FAKEY1");
Secret::Identifier keyId() {
    return Secret::Identifier(QStringLiteral("FelisAuth/vault-key-v1"), QString(),
                              QStringLiteral("org.sailfishos.secrets.plugin.storage.sqlite"));
}
QString attemptsPath() {
    const QString dir = QDir::homePath() + QStringLiteral("/.config/harbour.felisauth/harbour-felisauth");
    QDir().mkpath(dir);
    return dir + QStringLiteral("/pin-security.conf");
}
void wipe(QByteArray &data) {
    if (!data.isEmpty()) sodium_memzero(data.data(), static_cast<size_t>(data.size()));
    data.clear();
}
bool validPin(const QString &pin) {
    if (pin.size() != 6) return false;
    for (QChar c : pin) if (c.unicode() < '0' || c.unicode() > '9') return false;
    return true;
}
bool validBlob(const QByteArray &blob) {
    const FnpPin::Pepper pepper{};
    return blob.startsWith(magic) && blob.size() > magic.size() + int(pepper.size()) && blob.size() <= 4096;
}
QString errorText(const Result &result) {
    return QStringLiteral("Secrets error %1: %2").arg(int(result.errorCode())).arg(result.errorMessage());
}
}

VaultKeyStore::VaultKeyStore(Database *db, QObject *parent)
    : QObject(parent), m_db(db), m_attempts(attemptsPath(), QSettings::IniFormat) {
    m_failures = qBound(0, m_attempts.value(QStringLiteral("failures"), 0).toInt(), 6);
    m_deadline = qMax(qint64(0), m_attempts.value(QStringLiteral("deadline"), 0).toLongLong());
    // Avoid a very long lockout after a system clock correction.
    m_deadline = qMin(m_deadline, QDateTime::currentMSecsSinceEpoch() + 60000);
    m_timer.setInterval(250);
    connect(&m_timer, &QTimer::timeout, this, [this]() {
        if (!retrySeconds()) m_timer.stop();
        emit changed();
    });
    if (retrySeconds()) m_timer.start();
    m_backgroundTimer.setSingleShot(true);
    m_backgroundTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_backgroundTimer, &QTimer::timeout, this, &VaultKeyStore::checkBackground);
    connect(qGuiApp, &QGuiApplication::applicationStateChanged,
            this, &VaultKeyStore::applicationStateChanged);
    auto bus = QDBusConnection::systemBus();
    m_displaySubscribed = bus.connect("com.nokia.mce", "/com/nokia/mce/signal", "com.nokia.mce.signal",
                                      "display_status_ind", this, SLOT(displayChanged(QString)));
    m_tkSubscribed = bus.connect("com.nokia.mce", "/com/nokia/mce/signal", "com.nokia.mce.signal",
                                 "tklock_mode_ind", this, SLOT(tkChanged(QString)));
    auto *watcher = new QDBusServiceWatcher(QStringLiteral("com.nokia.mce"), bus,
                                           QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &, const QString &, const QString &) {
        ++m_displayGeneration; ++m_tkGeneration;
        m_displayKnown = m_tkKnown = false;
        emit clipboardClearRequested();
        if (m_db->isOpen()) lockVault();
        queryMce(true); queryMce(false);
    });
    queryMce(true); queryMce(false);
}
VaultKeyStore::~VaultKeyStore() { wipe(m_blob); FaVault::wipe(m_pendingKey); }
int VaultKeyStore::retrySeconds() const {
    const qint64 left = m_deadline - QDateTime::currentMSecsSinceEpoch();
    return left > 0 ? int(qMin(qint64(60), (left + 999) / 1000)) : 0;
}
bool VaultKeyStore::persistAttempts(int failures, qint64 deadline) {
    m_failures = failures;
    m_deadline = deadline;
    m_attempts.setValue(QStringLiteral("failures"), failures);
    m_attempts.setValue(QStringLiteral("deadline"), deadline);
    m_attempts.sync();
    if (retrySeconds()) m_timer.start(); else m_timer.stop();
    return m_attempts.status() == QSettings::NoError &&
            QFile::setPermissions(m_attempts.fileName(), QFile::ReadOwner | QFile::WriteOwner);
}
void VaultKeyStore::finish(const QString &state, const QString &message) {
    // A Secrets system dialog can temporarily take foreground focus. Never
    // expose a just-created vault until the app is active again.
    if (state == QStringLiteral("unlocked") && (m_abandoned || !canEnter())) {
        m_db->lock();
        m_abandoned = true;
    }
    m_busy = false;
    FaVault::wipe(m_pendingKey);
    m_hasPendingKey = false;
    if (m_abandoned || state != QStringLiteral("locked")) wipe(m_blob);
    m_state = m_abandoned ? QStringLiteral("idle") : state;
    m_message = m_abandoned ? QString() : message;
    m_abandoned = false;
    emit changed();
}
void VaultKeyStore::leave() {
    if (m_busy) { m_abandoned = true; wipe(m_blob); FaVault::wipe(m_pendingKey); m_hasPendingKey = false; return; }
    finish(QStringLiteral("idle"), QString());
}
void VaultKeyStore::load() {
    if (m_busy || !canEnter() || m_state == QStringLiteral("unlocked")) return;
    wipe(m_blob);
    m_abandoned = false;
    m_busy = true;
    m_state = QStringLiteral("idle");
    m_message = tr("Reading protected key...");
    emit changed();
    readStored(false);
}
void VaultKeyStore::readStored(bool verifyWrite) {
    auto *r = new StoredSecretRequest(this);
    r->setManager(&m_manager);
    r->setIdentifier(keyId());
    r->setUserInteractionMode(SecretManager::SystemInteraction);
    connect(r, &Request::statusChanged, this, [this,r,verifyWrite]() {
        if (r->status() != Request::Finished) return;
        const auto result = r->result();
        if (m_abandoned) {
            finish(QStringLiteral("idle"), QString());
        } else if (result.code() == Result::Succeeded) {
            QByteArray blob = r->secret().data();
            if (!validBlob(blob) || (verifyWrite && blob != m_blob)) {
                finish(QStringLiteral("error"), tr("Stored key is invalid or read-back differs. Nothing will be overwritten."));
            } else if (verifyWrite && m_hasPendingKey && canEnter()) {
                QString error;
                const bool opened = persistAttempts(0, 0) && m_db->unlock(m_pendingKey, error);
                if (!opened && error.isEmpty()) error = tr("Cannot reset PIN attempt limit.");
                finish(opened ? QStringLiteral("unlocked") : QStringLiteral("error"), error);
            } else {
                wipe(m_blob);
                m_blob = blob;
                finish(QStringLiteral("locked"), tr("Enter your PIN."));
            }
            // Qt and the Secrets service may still hold their own copies.
            wipe(blob);
        } else if (!verifyWrite && result.errorCode() == Result::InvalidSecretError) {
            if (m_db->hasVault())
                finish(QStringLiteral("error"), tr("Protected key is missing. Existing vault will not be overwritten."));
            else
                finish(QStringLiteral("missing"), tr("Create your PIN."));
        } else {
            finish(QStringLiteral("error"), errorText(result));
        }
        r->deleteLater();
    });
    r->startRequest();
}
void VaultKeyStore::createPin(const QString &pin, const QString &confirmation) {
    if (m_busy || !canEnter() || m_state != QStringLiteral("missing") || m_db->hasVault()) return;
    if (!validPin(pin) || pin != confirmation) {
        m_message = tr("Enter two matching six-digit PINs."); emit changed(); return;
    }
    FaVault::Key key{};
    FnpPin::Pepper pepper{};
    FnpPin::Bytes raw, wrapped;
    QByteArray digits = pin.toLatin1();
    std::string password(digits.constData(), size_t(digits.size()));
    bool ok = FaVault::newKey(key) && FnpPin::newPepper(pepper);
    if (ok) {
        raw.assign(key.begin(), key.end());
        ok = FnpPin::seal(password, pepper, raw, wrapped);
    }
    if (ok) { m_pendingKey = key; m_hasPendingKey = true; }
    FaVault::wipe(key); FnpPin::wipe(raw);
    sodium_memzero(&password[0], password.size()); wipe(digits);
    if (!ok) {
        FnpPin::wipe(pepper); FnpPin::wipe(wrapped);
        finish(QStringLiteral("error"), tr("Key protection failed. No key stored.")); return;
    }
    m_blob = magic;
    m_blob.append(reinterpret_cast<const char *>(pepper.data()), int(pepper.size()));
    m_blob.append(reinterpret_cast<const char *>(wrapped.data()), int(wrapped.size()));
    FnpPin::wipe(pepper); FnpPin::wipe(wrapped);
    m_busy = true;
    m_message = tr("Storing protected key..."); emit changed();
    auto *r = new StoreSecretRequest(this);
    r->setManager(&m_manager);
    Secret s(keyId()); s.setType(Secret::TypeBlob); s.setData(m_blob);
    r->setSecretStorageType(StoreSecretRequest::StandaloneDeviceLockSecret);
    r->setDeviceLockUnlockSemantic(SecretManager::DeviceLockKeepUnlocked);
    r->setAccessControlMode(SecretManager::OwnerOnlyMode);
    r->setEncryptionPluginName(QStringLiteral("org.sailfishos.secrets.plugin.encryption.openssl"));
    r->setUserInteractionMode(SecretManager::SystemInteraction);
    r->setSecret(s);
    connect(r, &Request::statusChanged, this, [this,r]() {
        if (r->status() != Request::Finished) return;
        const auto result = r->result();
        r->deleteLater();
        if (m_abandoned) { finish(QStringLiteral("idle"), QString()); return; }
        if (result.code() == Result::Succeeded) readStored(true);
        else finish(QStringLiteral("error"), errorText(result));
    });
    r->startRequest();
}
void VaultKeyStore::verifyPin(const QString &pin) {
    if (m_busy || !canEnter() || m_state != QStringLiteral("locked") || retrySeconds() || !validPin(pin) || !validBlob(m_blob)) return;
    // Charge an attempt before decryption, so killing the app cannot skip its delay.
    const int failures = qMin(6, m_failures + 1);
    const int delay = qMin(60, 1 << failures);
    if (!persistAttempts(failures, QDateTime::currentMSecsSinceEpoch() + delay * 1000LL)) {
        finish(QStringLiteral("error"), tr("Cannot persist PIN attempt limit.")); return;
    }
    FnpPin::Pepper pepper{};
    const auto *data = reinterpret_cast<const unsigned char *>(m_blob.constData());
    std::copy(data + magic.size(), data + magic.size() + pepper.size(), pepper.begin());
    FnpPin::Bytes wrapped(data + magic.size() + pepper.size(), data + m_blob.size()), raw;
    QByteArray digits = pin.toLatin1();
    std::string password(digits.constData(), size_t(digits.size()));
    const bool ok = FnpPin::open(password, pepper, wrapped, raw) && raw.size() == FaVault::Key{}.size();
    sodium_memzero(&password[0], password.size()); wipe(digits);
    FnpPin::wipe(pepper); FnpPin::wipe(wrapped);
    if (ok) {
        if (!persistAttempts(0, 0)) { FnpPin::wipe(raw); finish(QStringLiteral("error"), tr("Cannot reset PIN attempt limit.")); return; }
        FaVault::Key key{};
        std::copy(raw.begin(), raw.end(), key.begin());
        FnpPin::wipe(raw);
        QString error;
        const bool opened = m_db->unlock(key, error);
        FaVault::wipe(key);
        finish(opened ? QStringLiteral("unlocked") : QStringLiteral("error"), error);
    } else {
        FnpPin::wipe(raw);
        // Start the full delay after the (potentially slow) key derivation.
        if (!persistAttempts(failures, QDateTime::currentMSecsSinceEpoch() + delay * 1000LL)) {
            finish(QStringLiteral("error"), tr("Cannot persist PIN attempt limit.")); return;
        }
        m_message = tr("Incorrect PIN or damaged protected key."); emit changed();
    }
}


bool VaultKeyStore::deviceBlocked() const {
    return (m_displayKnown && m_screenOff) || (m_tkKnown && m_tkLocked);
}
bool VaultKeyStore::canEnter() const {
    return qGuiApp->applicationState() == Qt::ApplicationActive && !deviceBlocked();
}
bool VaultKeyStore::monitorReady() const {
    return m_displaySubscribed && m_tkSubscribed && m_displayKnown && m_tkKnown;
}
void VaultKeyStore::setLockSeconds(int seconds) {
    m_lockSeconds = qBound(0, seconds, 300);
    if (qGuiApp->applicationState() != Qt::ApplicationActive) checkBackground();
}
void VaultKeyStore::lockNow() {
    // Clear even if the vault was already locked in the background.
    emit clipboardClearRequested();
    lockVault();
}
void VaultKeyStore::lockVault() {
    m_backgroundTimer.stop();
    m_backgroundElapsed.invalidate();
    m_backgroundSince = 0;
    emit clearPinEntry();
    if (!m_db->isOpen()) {
        // In-flight Secrets requests cannot be recalled reliably. Ignore their
        // results and discard our pending plaintext key instead.
        if (m_busy) { m_abandoned = true; wipe(m_blob); FaVault::wipe(m_pendingKey); m_hasPendingKey = false; }
        else if (m_state == QStringLiteral("locked")) finish(QStringLiteral("idle"), QString());
        return;
    }
    emit aboutToLock();
    m_db->lock();
    wipe(m_blob);
    FaVault::wipe(m_pendingKey);
    m_hasPendingKey = false;
    m_state = QStringLiteral("idle");
    m_message.clear();
    emit vaultLocked();
    emit changed();
}
void VaultKeyStore::checkBackground() {
    if (!m_db->isOpen()) {
        if (!monitorReady() || deviceBlocked()) emit clipboardClearRequested();
        return;
    }
    if (!monitorReady() || deviceBlocked()) { lockNow(); return; }
    // A normal app switch locks the vault, but keeps the copied code
    // available for its original clipboard timeout.
    if (m_lockSeconds == 0) { lockVault(); return; }
    if (!m_backgroundElapsed.isValid()) {
        m_backgroundElapsed.start();
        m_backgroundSince = QDateTime::currentMSecsSinceEpoch();
    }
    const qint64 wall = QDateTime::currentMSecsSinceEpoch() - m_backgroundSince;
    const qint64 left = qint64(m_lockSeconds) * 1000 - qMax(wall, m_backgroundElapsed.elapsed());
    if (wall < 0) lockNow();
    else if (left <= 0) lockVault();
    else m_backgroundTimer.start(int(left));
}
void VaultKeyStore::applicationStateChanged(Qt::ApplicationState state) {
    if (state == Qt::ApplicationActive) {
        // Recheck the deadline after suspend, even if the timer did not run.
        if (m_backgroundElapsed.isValid()) checkBackground();
        m_backgroundTimer.stop();
        m_backgroundElapsed.invalidate();
        m_backgroundSince = 0;
        queryMce(true); queryMce(false);
    } else {
        emit clearPinEntry();
        checkBackground();
    }
    emit changed();
}
void VaultKeyStore::displayChanged(const QString &value) {
    ++m_displayGeneration;
    m_displayKnown = value == "on" || value == "dim" || value == "off";
    m_screenOff = value == "off";
    if (m_screenOff || (!m_displayKnown && qGuiApp->applicationState() != Qt::ApplicationActive)) lockNow();
    emit changed();
}
void VaultKeyStore::tkChanged(const QString &value) {
    ++m_tkGeneration;
    m_tkKnown = !value.isEmpty();
    m_tkLocked = m_tkKnown && value != "unlocked" && value != "silent-unlocked";
    if (m_tkLocked || (!m_tkKnown && qGuiApp->applicationState() != Qt::ApplicationActive)) lockNow();
    emit changed();
}
void VaultKeyStore::queryMce(bool display) {
    const quint64 generation = display ? ++m_displayGeneration : ++m_tkGeneration;
    const auto msg = QDBusMessage::createMethodCall("com.nokia.mce", "/com/nokia/mce/request",
            "com.nokia.mce.request", display ? "get_display_status" : "get_tklock_mode");
    auto *watch = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg, 3000), this);
    connect(watch, &QDBusPendingCallWatcher::finished, this, [this, watch, display, generation]() {
        QDBusPendingReply<QString> reply = *watch;
        if (generation == (display ? m_displayGeneration : m_tkGeneration)) {
            if (!reply.isError()) {
                if (display) displayChanged(reply.value()); else tkChanged(reply.value());
            } else {
                if (display) m_displayKnown = false; else m_tkKnown = false;
                if (qGuiApp->applicationState() != Qt::ApplicationActive) checkBackground();
                emit changed();
            }
        }
        watch->deleteLater();
    });
}
