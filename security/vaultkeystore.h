#ifndef FELISAUTH_VAULTKEYSTORE_H
#define FELISAUTH_VAULTKEYSTORE_H

#include <QObject>
#include <QByteArray>
#include <QSettings>
#include <QTimer>
#include <Secrets/secretmanager.h>
#include "vaultcrypto.h"

class Database;

// Releases the protected key only to the encrypted account store.
class VaultKeyStore : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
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
signals:
    void changed();
private:
    void finish(const QString &state, const QString &message);
    void readStored(bool verifyWrite);
    bool persistAttempts(int failures, qint64 deadline);
    Database *m_db;
    Sailfish::Secrets::SecretManager m_manager;
    QSettings m_attempts;
    QTimer m_timer;
    QByteArray m_blob;
    FaVault::Key m_pendingKey{};
    bool m_hasPendingKey = false;
    QString m_state = QStringLiteral("idle");
    QString m_message;
    bool m_busy = false;
    bool m_abandoned = false;
    int m_failures = 0;
    qint64 m_deadline = 0;
};
#endif
