#ifndef FELISAUTH_VAULTKEYSTORE_H
#define FELISAUTH_VAULTKEYSTORE_H

#include <QObject>
#include <QByteArray>
#include <QTimer>
#include <QElapsedTimer>
#include <Qt>
#include <Secrets/secretmanager.h>
#include "vaultcrypto.h"

class Database;

// Releases the protected key only to the encrypted account store.
class VaultKeyStore : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(bool canEnter READ canEnter NOTIFY changed)
    Q_PROPERTY(bool monitorReady READ monitorReady NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString changeMessage READ changeMessage NOTIFY changed)
    Q_PROPERTY(bool changeDone READ changeDone NOTIFY changed)
    Q_PROPERTY(int retrySeconds READ retrySeconds NOTIFY changed)
public:
    explicit VaultKeyStore(Database *db, QObject *parent = nullptr);
    ~VaultKeyStore() override;
    QString state() const { return m_state; }
    QString message() const { return m_message; }
    bool busy() const { return m_busy; }
    int retrySeconds() const;
    Q_INVOKABLE void load();
    Q_INVOKABLE void createPin(const QString &pin, const QString &confirmation);
    Q_INVOKABLE void verifyPin(const QString &pin);
    Q_INVOKABLE void leave();
    Q_INVOKABLE void beginPinChange();
    Q_INVOKABLE void changePin(const QString &oldPin, const QString &newPin, const QString &confirmation);
    QString changeMessage() const { return m_changeMessage; }
    bool changeDone() const { return m_changeDone; }
    Q_INVOKABLE void lockNow();
    Q_INVOKABLE void resetVault();
    bool canEnter() const;
    void setLockSeconds(int seconds);
signals:
    void changed();
    void aboutToLock();
    void clipboardClearRequested();
    void vaultLocked();
    void clearPinEntry();
private slots:
    void displayChanged(const QString &value);
    void tkChanged(const QString &value);
    void applicationStateChanged(Qt::ApplicationState state);
private:
    void queryMce(bool display);
    void checkBackground();
    void lockVault();
    bool monitorReady() const;
    bool deviceBlocked() const;
    QTimer m_backgroundTimer;
    QElapsedTimer m_backgroundElapsed;
    qint64 m_backgroundSince = 0;
    int m_lockSeconds = 30;
    bool m_displaySubscribed = false, m_tkSubscribed = false;
    bool m_displayKnown = false, m_tkKnown = false;
    bool m_screenOff = false, m_tkLocked = false;
    quint64 m_displayGeneration = 0, m_tkGeneration = 0;
    void finish(const QString &state, const QString &message);
    void readStored(bool verifyWrite);
    void finishChange(const QString &message, bool done = false);
    void storeReplacement();
    void verifyReplacement();
    void cleanupInactive(bool changedPin);
    void deleteResetSlot(int slot);
    void finishReset(const QString &message, bool success);
    int m_slot = 0;
    QByteArray m_replacement;
    QString m_changeMessage;
    bool m_changeDone = false;
    bool persistAttempts(int failures, int delaySeconds);
    Database *m_db;
    Sailfish::Secrets::SecretManager m_manager;
    QTimer m_timer;
    QByteArray m_blob;
    FaVault::Key m_pendingKey{};
    bool m_hasPendingKey = false;
    QString m_state = QStringLiteral("idle");
    QString m_message;
    bool m_busy = false;
    bool m_abandoned = false;
    int m_failures = 0;
    QElapsedTimer m_retryElapsed;
    int m_retryDelayMs = 0;
    bool m_attemptStateValid = true;
};
#endif
