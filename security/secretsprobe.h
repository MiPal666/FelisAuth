#ifndef FELISAUTH_SECRETSPROBE_H
#define FELISAUTH_SECRETSPROBE_H

#include <QObject>
#include <QString>
#include <Secrets/secretmanager.h>

// Development-only probe. Never accesses the vault or account database.
class SecretsProbe : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
public:
    explicit SecretsProbe(QObject *parent = nullptr) : QObject(parent) {}
    bool busy() const { return m_busy; }
    QString status() const { return m_status; }
    Q_INVOKABLE void store();
    Q_INVOKABLE void read();
    Q_INVOKABLE void remove();
signals:
    void changed();
private:
    void report(bool busy, const QString &status);
    Sailfish::Secrets::SecretManager m_manager;
    bool m_busy = false;
    QString m_status = QStringLiteral("Ready");
};
#endif
