#include "vaultkeystore.h"
#include "pincrypto.h"
#include "vaultcrypto.h"
#include "../src/database.h"
#include <Secrets/secret.h>
#include <Secrets/storesecretrequest.h>
#include <Secrets/storedsecretrequest.h>
#include <Secrets/deletesecretrequest.h>
#include <QDateTime>
#include <QGuiApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <algorithm>
#include <string>
#include <sodium.h>

using namespace Sailfish::Secrets;
namespace {
const QByteArray magic("FAKEY1");
Secret::Identifier keyId(int slot) {
    return Secret::Identifier(slot == 0 ? QStringLiteral("FelisAuth/vault-key-v1") : QStringLiteral("FelisAuth/vault-key-v1-b"), QString(),
                              QStringLiteral("org.sailfishos.secrets.plugin.storage.sqlite"));
}
QString attemptsPath() {
    const QString dir = QDir::homePath() + QStringLiteral("/.config/harbour.felisauth/harbour-felisauth");
    QDir().mkpath(dir);
    return dir + QStringLiteral("/pin-security.conf");
}
QString slotPath() { return QFileInfo(attemptsPath()).absolutePath() + QStringLiteral("/pin-key-slot"); }
int readSlot() {
    const QString path = slotPath();
    const QFileInfo info(path);
    if (!info.exists() && !info.isSymLink()) return 0; // pre-rotation installations
    if (!info.isFile() || info.isSymLink()) return -1;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return -1;
    const QByteArray bytes = f.read(3);
    if (f.error() != QFile::NoError || !f.atEnd()) return -1;
    return bytes == "0\n" ? 0 : bytes == "1\n" ? 1 : -1;
}
bool writeSlot(int slot) {
    QSaveFile f(slotPath());
    f.setDirectWriteFallback(false);
    if (!f.open(QIODevice::WriteOnly)) return false;
    if (!f.setPermissions(QFile::ReadOwner | QFile::WriteOwner) || f.write(slot == 0 ? "0\n" : "1\n", 2) != 2) {
        f.cancelWriting(); return false;
    }
    return f.commit();
}
void wipe(QByteArray &data) {
    if (!data.isEmpty()) sodium_memzero(data.data(), static_cast<size_t>(data.size()));
    data.clear();
}
bool validPin(const QString &pin) {
    if (pin.size() < 6 || pin.size() > 12) return false;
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
    : QObject(parent), m_db(db) {
    const QString path = attemptsPath();
    const QFileInfo info(path);
    if (info.exists() || info.isSymLink()) {
        if (!info.isFile() || info.isSymLink() || info.size() > 4096) {
            m_attemptStateValid = false;
        } else {
            QSettings attempts(path, QSettings::IniFormat);
            bool countOk = false, deadlineOk = false;
            const int failures = attempts.value(QStringLiteral("failures")).toInt(&countOk);
            const qint64 deadline = attempts.value(QStringLiteral("deadline")).toLongLong(&deadlineOk);
            m_attemptStateValid = attempts.status() == QSettings::NoError &&
                    countOk && failures >= 0 && failures <= 6 && deadlineOk && deadline >= 0 &&
                    ((failures == 0) == (deadline == 0));
            if (m_attemptStateValid) m_failures = failures;
        }
    }
    // A restart never shortens a charged attempt, even if the wall clock changed.
    // Reapply at most 60 seconds; elapsed time in this process is monotonic.
    if (m_failures > 0) {
        m_retryDelayMs = qMin(60, 1 << m_failures) * 1000;
        m_retryElapsed.start();
    }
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
VaultKeyStore::~VaultKeyStore() { wipe(m_replacement); wipe(m_blob); FaVault::wipe(m_pendingKey); }
int VaultKeyStore::retrySeconds() const {
    if (!m_retryElapsed.isValid()) return 0;
    const qint64 left = qint64(m_retryDelayMs) - m_retryElapsed.elapsed();
    return left > 0 ? int(qMin(qint64(60), (left + 999) / 1000)) : 0;
}
bool VaultKeyStore::persistAttempts(int failures, int delaySeconds) {
    // Preserve the legacy INI format for rollback. The wall-clock deadline is
    // informational for this version; only the monotonic timer permits retry.
    const QString path = attemptsPath();
    const QFileInfo info(path);
    if (info.isSymLink() || (info.exists() && !info.isFile())) {
        m_attemptStateValid = false; return false;
    }
    const qint64 deadline = delaySeconds ? QDateTime::currentMSecsSinceEpoch() + delaySeconds * 1000LL : 0;
    const QByteArray data = "[General]\nfailures=" + QByteArray::number(failures) +
            "\ndeadline=" + QByteArray::number(qMax(qint64(1), deadline)) + "\n";
    // A successful authentication uses a literal zero deadline.
    const QByteArray payload = delaySeconds ? data : QByteArray("[General]\nfailures=0\ndeadline=0\n");
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly) ||
            !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner) ||
            file.write(payload) != payload.size() || !file.commit()) {
        m_attemptStateValid = false; return false;
    }
    m_attemptStateValid = true;
    m_failures = failures;
    m_retryDelayMs = delaySeconds * 1000;
    if (delaySeconds) { m_retryElapsed.start(); m_timer.start(); }
    else { m_retryElapsed.invalidate(); m_timer.stop(); }
    return true;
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
    if (m_abandoned || (state != QStringLiteral("locked") && state != QStringLiteral("unlocked"))) wipe(m_blob);
    m_state = m_abandoned ? QStringLiteral("idle") : state;
    m_message = m_abandoned ? QString() : message;
    m_abandoned = false;
    // A previous process may have stopped after switching slots but before
    // removing the old wrapper. Retry cleanup only after authentication.
    if (m_state == QStringLiteral("unlocked") && QFileInfo(slotPath()).exists()) {
        m_busy = true;
        cleanupInactive(false);
    }
    emit changed();
}
void VaultKeyStore::leave() {
    if (m_busy) { m_abandoned = true; wipe(m_blob); FaVault::wipe(m_pendingKey); m_hasPendingKey = false; return; }
    finish(QStringLiteral("idle"), QString());
}
void VaultKeyStore::load() {
    if (m_busy || !canEnter() || m_state == QStringLiteral("unlocked")) return;
    wipe(m_blob);
    if (m_db->resetPending()) {
        finish(QStringLiteral("resetPending"), tr("A previous reset is incomplete. Finish the reset to continue."));
        return;
    }
    if (!m_attemptStateValid) {
        finish(QStringLiteral("error"), tr("Cannot persist PIN attempt limit.")); return;
    }
    m_slot = readSlot();
    if (m_slot < 0) { finish(QStringLiteral("error"), tr("Invalid PIN key selector. Nothing was overwritten.")); return; }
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
    r->setIdentifier(keyId(m_slot));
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
        m_message = tr("Enter two matching PINs (6–12 digits)."); emit changed(); return;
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
    Secret s(keyId(m_slot)); s.setType(Secret::TypeBlob); s.setData(m_blob);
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
    if (m_busy || !m_attemptStateValid || !canEnter() || m_state != QStringLiteral("locked") || retrySeconds() || !validPin(pin) || !validBlob(m_blob)) return;
    // Charge an attempt before decryption, so killing the app cannot skip its delay.
    const int failures = qMin(6, m_failures + 1);
    const int delay = qMin(60, 1 << failures);
    if (!persistAttempts(failures, delay)) {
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
        if (!persistAttempts(failures, delay)) {
            finish(QStringLiteral("error"), tr("Cannot persist PIN attempt limit.")); return;
        }
        m_message = tr("Incorrect PIN or damaged protected key."); emit changed();
    }
}


void VaultKeyStore::beginPinChange() {
    if (!m_db->isOpen() || m_busy) return;
    if (m_changeDone && m_changeMessage == tr("PIN changed successfully.")) m_changeMessage.clear();
    m_changeDone = false;
    // Preserve a cleanup warning until the user actually tries another change.
    emit changed();
}
void VaultKeyStore::changePin(const QString &oldPin, const QString &newPin, const QString &confirmation) {
    if (!m_db->isOpen() || m_state != QStringLiteral("unlocked") || !canEnter() || m_busy || retrySeconds()) return;
    if (!m_attemptStateValid) { m_changeMessage = tr("Cannot persist PIN attempt limit."); emit changed(); return; }
    m_changeDone = false;
    if (!validPin(oldPin) || !validPin(newPin) || newPin != confirmation || oldPin == newPin || !validBlob(m_blob)) {
        m_changeMessage = tr("Enter the current PIN and a different matching new PIN."); emit changed(); return;
    }
    const int failures = qMin(6, m_failures + 1);
    const int delay = qMin(60, 1 << failures);
    if (!persistAttempts(failures, delay)) {
        m_changeMessage = tr("Cannot persist PIN attempt limit."); emit changed(); return;
    }
    FnpPin::Pepper pepper{};
    const auto *data = reinterpret_cast<const unsigned char *>(m_blob.constData());
    std::copy(data + magic.size(), data + magic.size() + pepper.size(), pepper.begin());
    FnpPin::Bytes wrapped(data + magic.size() + pepper.size(), data + m_blob.size()), raw;
    QByteArray digits = oldPin.toLatin1();
    std::string password(digits.constData(), size_t(digits.size()));
    bool ok = FnpPin::open(password, pepper, wrapped, raw) && raw.size() == FaVault::Key{}.size();
    sodium_memzero(&password[0], password.size()); wipe(digits);
    FnpPin::wipe(pepper); FnpPin::wipe(wrapped);
    FaVault::Key key{};
    if (ok) { std::copy(raw.begin(), raw.end(), key.begin()); ok = m_db->matchesKey(key); }
    FaVault::wipe(key);
    if (!ok) {
        FnpPin::wipe(raw);
        const bool persisted = persistAttempts(failures, delay);
        m_changeMessage = persisted ? tr("Incorrect current PIN.") : tr("Cannot persist PIN attempt limit.");
        emit changed(); return;
    }
    if (!persistAttempts(0, 0)) {
        FnpPin::wipe(raw); m_changeMessage = tr("Cannot reset PIN attempt limit."); emit changed(); return;
    }
    digits = newPin.toLatin1(); password.assign(digits.constData(), size_t(digits.size()));
    ok = FnpPin::newPepper(pepper) && FnpPin::seal(password, pepper, raw, wrapped);
    // Check the candidate locally before touching secure storage.
    FnpPin::Bytes check;
    if (ok) ok = FnpPin::open(password, pepper, wrapped, check) && check == raw;
    sodium_memzero(&password[0], password.size()); wipe(digits);
    FnpPin::wipe(raw); FnpPin::wipe(check);
    if (!ok) {
        FnpPin::wipe(pepper); FnpPin::wipe(wrapped);
        m_changeMessage = tr("Key protection failed. No key stored."); emit changed(); return;
    }
    // Create a durable selector even before staging the first rotation.
    // If interrupted, the next successful unlock can clean the inactive slot.
    if (readSlot() != m_slot || !writeSlot(m_slot)) {
        FnpPin::wipe(pepper); FnpPin::wipe(wrapped);
        m_changeMessage = tr("Cannot save PIN key selector. Current PIN remains valid."); emit changed(); return;
    }
    wipe(m_replacement);
    m_replacement = magic;
    m_replacement.append(reinterpret_cast<const char *>(pepper.data()), int(pepper.size()));
    m_replacement.append(reinterpret_cast<const char *>(wrapped.data()), int(wrapped.size()));
    FnpPin::wipe(pepper); FnpPin::wipe(wrapped);
    m_busy = true; m_abandoned = false;
    m_changeMessage = tr("Changing PIN..."); emit changed();
    // Delete only the INACTIVE slot, never the currently selected wrapper.
    auto *r = new DeleteSecretRequest(this);
    r->setManager(&m_manager); r->setIdentifier(keyId(1 - m_slot));
    r->setUserInteractionMode(SecretManager::SystemInteraction);
    connect(r, &Request::statusChanged, this, [this,r]() {
        if (r->status() != Request::Finished) return;
        const auto result = r->result(); r->deleteLater();
        if (m_abandoned || !canEnter() || !m_db->isOpen()) { finishChange(tr("PIN change interrupted. Current PIN remains valid.")); return; }
        if (result.code() != Result::Succeeded && result.errorCode() != Result::InvalidSecretError) {
            finishChange(errorText(result)); return;
        }
        storeReplacement();
    });
    r->startRequest();
}
void VaultKeyStore::storeReplacement() {
    auto *r = new StoreSecretRequest(this);
    r->setManager(&m_manager);
    Secret s(keyId(1 - m_slot)); s.setType(Secret::TypeBlob); s.setData(m_replacement);
    r->setSecretStorageType(StoreSecretRequest::StandaloneDeviceLockSecret);
    r->setDeviceLockUnlockSemantic(SecretManager::DeviceLockKeepUnlocked);
    r->setAccessControlMode(SecretManager::OwnerOnlyMode);
    r->setEncryptionPluginName(QStringLiteral("org.sailfishos.secrets.plugin.encryption.openssl"));
    r->setUserInteractionMode(SecretManager::SystemInteraction); r->setSecret(s);
    connect(r, &Request::statusChanged, this, [this,r]() {
        if (r->status() != Request::Finished) return;
        const auto result = r->result(); r->deleteLater();
        if (m_abandoned || !canEnter() || !m_db->isOpen()) { finishChange(tr("PIN change interrupted. Current PIN remains valid.")); return; }
        if (result.code() != Result::Succeeded) { finishChange(errorText(result)); return; }
        verifyReplacement();
    });
    r->startRequest();
}
void VaultKeyStore::verifyReplacement() {
    auto *r = new StoredSecretRequest(this);
    r->setManager(&m_manager); r->setIdentifier(keyId(1 - m_slot));
    r->setUserInteractionMode(SecretManager::SystemInteraction);
    connect(r, &Request::statusChanged, this, [this,r]() {
        if (r->status() != Request::Finished) return;
        const auto result = r->result();
        QByteArray blob = r->secret().data(); r->deleteLater();
        const bool matches = validBlob(blob) && blob == m_replacement; wipe(blob);
        if (m_abandoned || !canEnter() || !m_db->isOpen()) { finishChange(tr("PIN change interrupted. Current PIN remains valid.")); return; }
        if (result.code() != Result::Succeeded) { finishChange(errorText(result)); return; }
        if (!matches || !writeSlot(1 - m_slot)) { finishChange(tr("PIN change could not be verified or committed. Current PIN remains valid.")); return; }
        // Commit point. The new slot is authoritative; never revert to the old PIN.
        m_slot = 1 - m_slot;
        wipe(m_blob); m_blob = m_replacement; wipe(m_replacement);
        cleanupInactive(true);
    });
    r->startRequest();
}
void VaultKeyStore::cleanupInactive(bool changedPin) {
    auto *r = new DeleteSecretRequest(this);
    r->setManager(&m_manager); r->setIdentifier(keyId(1 - m_slot));
    r->setUserInteractionMode(SecretManager::PreventInteraction);
    connect(r, &Request::statusChanged, this, [this,r,changedPin]() {
        if (r->status() != Request::Finished) return;
        const auto result = r->result(); r->deleteLater();
        const bool ok = result.code() == Result::Succeeded || result.errorCode() == Result::InvalidSecretError;
        if (!ok) finishChange(tr("The active PIN is valid, but the old protected key could not be removed. Unlock again to retry cleanup."), changedPin);
        else finishChange(changedPin ? tr("PIN changed successfully.") : QString(), changedPin);
    });
    r->startRequest();
}
void VaultKeyStore::finishChange(const QString &message, bool done) {
    wipe(m_replacement);
    m_busy = false;
    m_changeDone = done && !m_abandoned && m_db->isOpen();
    m_changeMessage = !m_abandoned && m_db->isOpen() ? message : QString();
    m_abandoned = false;
    emit changed();
}

void VaultKeyStore::resetVault() {
    if (m_busy || !canEnter() || m_db->isOpen() ||
            (m_state != QStringLiteral("locked") && m_state != QStringLiteral("error") &&
             m_state != QStringLiteral("resetPending"))) return;
    if (!m_db->beginReset()) {
        m_message = tr("Cannot record reset intent. No reset was started.");
        emit changed(); return;
    }
    m_busy = true;
    m_abandoned = false;
    m_state = QStringLiteral("resetPending");
    m_message = tr("Deleting protected keys and local accounts...");
    wipe(m_blob); wipe(m_replacement); FaVault::wipe(m_pendingKey); m_hasPendingKey = false;
    emit clipboardClearRequested();
    emit clearPinEntry();
    emit changed();
    deleteResetSlot(0);
}
void VaultKeyStore::deleteResetSlot(int slot) {
    auto *r = new DeleteSecretRequest(this);
    r->setManager(&m_manager); r->setIdentifier(keyId(slot));
    r->setUserInteractionMode(SecretManager::SystemInteraction);
    connect(r, &Request::statusChanged, this, [this,r,slot]() {
        if (r->status() != Request::Finished) return;
        const auto result = r->result(); r->deleteLater();
        if (result.code() != Result::Succeeded && result.errorCode() != Result::InvalidSecretError) {
            finishReset(tr("Reset incomplete. Could not remove a protected key.") + QStringLiteral(" ") + errorText(result), false);
            return;
        }
        // A confirmed reset continues even if a system dialog or device lock
        // interrupts the UI. No plaintext key is needed for this operation.
        if (slot == 0) { deleteResetSlot(1); return; }
        if (!m_db->eraseResetData()) {
            finishReset(tr("Reset incomplete. Could not remove local account files."), false); return;
        }
        const QFileInfo selector(slotPath());
        if ((selector.exists() || selector.isSymLink()) && !QFile::remove(slotPath())) {
            finishReset(tr("Reset incomplete. Could not remove the PIN key selector."), false); return;
        }
        if (!persistAttempts(0, 0) || !m_db->finishReset()) {
            finishReset(tr("Reset incomplete. Could not finish resetting security settings."), false); return;
        }
        m_slot = 0;
        finishReset(tr("Vault reset. Create a new PIN, then restore your backup."), true);
    });
    r->startRequest();
}
void VaultKeyStore::finishReset(const QString &message, bool success) {
    // Do not call finish(): its abandonment logic is for unlock operations.
    // Even after a lock or app switch, an explicitly confirmed reset must
    // retain its pending status until all steps have completed.
    m_busy = false;
    m_abandoned = false;
    m_changeDone = false;
    m_changeMessage.clear();
    m_state = success ? QStringLiteral("missing") : QStringLiteral("resetPending");
    m_message = message;
    emit changed();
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
        if (m_busy) { m_abandoned = true; wipe(m_replacement); wipe(m_blob); FaVault::wipe(m_pendingKey); m_hasPendingKey = false; }
        else if (m_state == QStringLiteral("locked")) finish(QStringLiteral("idle"), QString());
        return;
    }
    if (m_busy) m_abandoned = true;
    wipe(m_replacement);
    m_changeMessage.clear();
    m_changeDone = false;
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
