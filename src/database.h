#ifndef DATABASE_H
#define DATABASE_H

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QString>
#include <QLockFile>
#include <memory>
#include "../security/vaultcrypto.h"

class Database : public QObject
{
    Q_OBJECT
public:
    explicit Database(QObject *parent = nullptr);
    ~Database();
    // Only prepares the private directory and acquires the process lock.
    bool initialize();
    bool hasVault() const;
    bool resetPending() const;
    bool beginReset();
    bool eraseResetData();
    bool finishReset();
    bool unlock(const FaVault::Key &key, QString &error);
    void lock();
    bool isOpen() const { return m_open; }
    bool matchesKey(const FaVault::Key &key) const;
    Q_INVOKABLE QVariantList getAccounts();
    Q_INVOKABLE bool addAccount(const QString &issuer, const QString &name,
                                 const QString &secret, int digits, int period);
    Q_INVOKABLE bool updateAccount(int id, const QString &issuer, const QString &name,
                                    const QString &secret, int digits, int period);
    Q_INVOKABLE bool deleteAccount(int id);
    bool restoreAccounts(const QVariantList &accounts);
    Q_INVOKABLE bool accountExists(const QString &secret);
    Q_INVOKABLE QVariantMap mergePreview(const QVariantList &accounts, bool commit);
signals:
    void availabilityChanged();
private:
    bool readLegacy(QVariantList &accounts) const;
    bool save(const FaVault::Key &key, const QVariantList &accounts) const;
    bool read(const FaVault::Key &key, QVariantList &accounts) const;
    bool replaceAccounts(const QVariantList &accounts);
    QString m_dir;
    std::unique_ptr<QLockFile> m_lock;
    FaVault::Key m_key{};
    QVariantList m_accounts;
    bool m_open = false;
};
#endif
