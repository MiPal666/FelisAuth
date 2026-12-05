#include "database.h"
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSet>
#include <QRegExp>
#include <QStringList>
#include <QVariantMap>
#include <limits>
#include <sodium.h>

namespace {
const QFile::Permissions ownerOnly = QFile::ReadOwner | QFile::WriteOwner;
const qint64 maxEnvelope = 16 * 1024 * 1024 + 48;
const QString vaultName = QStringLiteral("/felisauth.vault");
const QString legacyName = QStringLiteral("/felisauth.db");
const QString markerName = QStringLiteral("/vault-initialized");
const QString resetName = QStringLiteral("/vault-reset-pending");

void wipe(QByteArray &bytes) {
    if (!bytes.isEmpty()) sodium_memzero(bytes.data(), size_t(bytes.size()));
    bytes.clear();
}
void clearAccounts(QVariantList &accounts) {
    // Best effort: Qt/QML/JSON may retain implicitly shared copies.
    for (QVariant &entry : accounts) {
        QVariantMap map = entry.toMap();
        entry.clear();
        QString secret = map.take(QStringLiteral("secret")).toString();
        secret.fill(QChar(0)); secret.clear();
    }
    accounts.clear();
}
QVariantMap account(int id, const QString &issuer, const QString &name,
                    const QString &secret, int digits, int period) {
    QVariantMap map;
    map.insert(QStringLiteral("id"), id);
    map.insert(QStringLiteral("issuer"), issuer);
    map.insert(QStringLiteral("name"), name);
    map.insert(QStringLiteral("secret"), secret);
    map.insert(QStringLiteral("digits"), digits);
    map.insert(QStringLiteral("period"), period);
    return map;
}
bool decode(const QByteArray &bytes, QVariantList &accounts) {
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) return false;
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("version")).toInt(-1) != 1 ||
            !root.value(QStringLiteral("accounts")).isArray()) return false;
    const QJsonArray rows = root.value(QStringLiteral("accounts")).toArray();
    QSet<int> ids;
    QVariantList result;
    for (const QJsonValue &value : rows) {
        if (!value.isObject()) return false;
        const QJsonObject row = value.toObject();
        const int id = row.value(QStringLiteral("id")).toInt(-1);
        const QJsonValue digits = row.value(QStringLiteral("digits"));
        const QJsonValue period = row.value(QStringLiteral("period"));
        if (id <= 0 || ids.contains(id) || !digits.isDouble() || !period.isDouble() ||
                double(digits.toInt()) != digits.toDouble() || double(period.toInt()) != period.toDouble() ||
                !row.value(QStringLiteral("issuer")).isString() ||
                !row.value(QStringLiteral("name")).isString() ||
                !row.value(QStringLiteral("secret")).isString()) return false;
        ids.insert(id);
        result.append(account(id, row.value(QStringLiteral("issuer")).toString(),
                              row.value(QStringLiteral("name")).toString(),
                              row.value(QStringLiteral("secret")).toString(),
                              digits.toInt(), period.toInt()));
    }
    accounts = result;
    return true;
}
bool atomicWrite(const QString &path, const QByteArray &bytes) {
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) return false;
    if (!file.setPermissions(ownerOnly) || file.write(bytes) != bytes.size()) {
        file.cancelWriting(); return false;
    }
    return file.commit();
}
bool present(const QString &path) {
    const QFileInfo info(path);
    return info.exists() || info.isSymLink();
}
}

Database::Database(QObject *parent) : QObject(parent) {}
Database::~Database() { lock(); }

bool Database::initialize() {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty() || !QDir().mkpath(dir) || !QFile::setPermissions(dir, ownerOnly | QFile::ExeOwner)) return false;
    m_dir = dir;
    m_lock.reset(new QLockFile(m_dir + QStringLiteral("/vault.lock")));
    m_lock->setStaleLockTime(0);
    if (!m_lock->tryLock(0)) { m_lock.reset(); return false; }
    return true;
}
bool Database::hasVault() const {
    return !m_dir.isEmpty() && (present(m_dir + vaultName) || present(m_dir + markerName) || resetPending());
}
bool Database::resetPending() const {
    return !m_dir.isEmpty() && present(m_dir + resetName);
}
bool Database::beginReset() {
    if (!m_lock || !m_lock->isLocked() || m_open) return false;
    if (resetPending()) {
        const QFileInfo info(m_dir + resetName);
        return info.isFile() && !info.isSymLink();
    }
    // Record intent before deleting any key or account data. Never implicitly
    // unlock or create a vault while a confirmed reset is incomplete.
    return atomicWrite(m_dir + resetName, QByteArray("1\n"));
}
bool Database::eraseResetData() {
    if (!m_lock || !m_lock->isLocked() || m_open || !resetPending()) return false;
    // This is an explicitly destructive reset, not a migration or recovery.
    const QStringList names = {vaultName, markerName, legacyName,
                               legacyName + "-journal", legacyName + "-wal", legacyName + "-shm"};
    for (const QString &name : names) {
        const QString path = m_dir + name;
        if (present(path) && !QFile::remove(path)) return false;
    }
    return true;
}
bool Database::finishReset() {
    if (!m_lock || !m_lock->isLocked() || m_open || !resetPending()) return false;
    // Caller has confirmed both Secrets slots are absent and settings reset.
    return QFile::remove(m_dir + resetName);
}
bool Database::matchesKey(const FaVault::Key &key) const {
    return m_open && sodium_memcmp(m_key.data(), key.data(), key.size()) == 0;
}
void Database::lock() {
    m_open = false;
    FaVault::wipe(m_key);
    clearAccounts(m_accounts);
    emit availabilityChanged();
}

bool Database::readLegacy(QVariantList &accounts) const {
    const QString path = m_dir + legacyName;
    if (!QFileInfo(path).isFile() || QFileInfo(path).isSymLink()) return false;
    // Never delete a journal or WAL without recovering it first. Fail closed.
    if (present(path + "-journal") || present(path + "-wal") || present(path + "-shm")) return false;
    const QString connection = QStringLiteral("felisauth-legacy-read");
    bool ok = false;
    QVariantList rows;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        db.setDatabaseName(path);
        if (db.open()) {
            QSqlQuery query(db);
            if (query.exec(QStringLiteral("PRAGMA quick_check")) && query.next() && query.value(0).toString() == QStringLiteral("ok") && !query.next()) {
                query.finish();
                if (query.exec(QStringLiteral("SELECT id, issuer, name, secret, digits, period FROM accounts ORDER BY sort_order, id"))) {
                    QSet<int> ids;
                    ok = true;
                    while (query.next()) {
                        bool validId = false;
                        const int id = query.value(0).toInt(&validId);
                        if (!validId || id <= 0 || ids.contains(id)) { ok = false; break; }
                        ids.insert(id);
                        rows.append(account(id, query.value(1).toString(), query.value(2).toString(),
                                            query.value(3).toString(), query.value(4).toInt(), query.value(5).toInt()));
                    }
                    if (query.lastError().isValid()) ok = false;
                }
            }
            query.finish();
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(connection);
    if (ok) accounts = rows;
    else clearAccounts(rows);
    return ok;
}
bool Database::save(const FaVault::Key &key, const QVariantList &accounts) const {
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("accounts"), QJsonArray::fromVariantList(accounts));
    QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Compact);
    const auto *start = reinterpret_cast<const unsigned char *>(json.constData());
    FaVault::Bytes plain(start, start + json.size()), sealed;
    wipe(json);
    const bool ok = FaVault::seal(key, plain, sealed);
    FaVault::wipe(plain);
    if (!ok) return false;
    const QByteArray bytes(reinterpret_cast<const char *>(sealed.data()), int(sealed.size()));
    FaVault::wipe(sealed);
    return atomicWrite(m_dir + vaultName, bytes);
}
bool Database::read(const FaVault::Key &key, QVariantList &accounts) const {
    const QString path = m_dir + vaultName;
    const QFileInfo info(path);
    if (!info.isFile() || info.isSymLink() || info.size() <= 0 || info.size() > maxEnvelope) return false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    const QByteArray bytes = file.read(maxEnvelope + 1);
    if (file.error() != QFile::NoError || bytes.size() != info.size() || !file.atEnd()) return false;
    const auto *start = reinterpret_cast<const unsigned char *>(bytes.constData());
    FaVault::Bytes sealed(start, start + bytes.size()), plain;
    if (!FaVault::open(key, sealed, plain)) return false;
    QByteArray json(reinterpret_cast<const char *>(plain.data()), int(plain.size()));
    FaVault::wipe(plain);
    const bool ok = decode(json, accounts);
    wipe(json);
    return ok;
}
bool Database::unlock(const FaVault::Key &key, QString &error) {
    if (!m_lock || !m_lock->isLocked() || m_open || resetPending()) {
        error = tr("Cannot access the vault directory."); return false;
    }
    const QString legacy = m_dir + legacyName;
    const QString path = m_dir + vaultName;
    const QString marker = m_dir + markerName;
    const bool oldExists = present(legacy);
    if (present(legacy + "-journal") || present(legacy + "-wal") || present(legacy + "-shm")) {
        error = tr("Legacy database has pending journal files. No data was removed."); return false;
    }
    QVariantList rows, oldRows;
    if (oldExists && !readLegacy(oldRows)) {
        error = tr("Cannot read the legacy database. No data was removed."); return false;
    }
    if (present(path)) {
        if (!read(key, rows)) {
            error = tr("Cannot decrypt or validate the vault. No data was removed."); return false;
        }
    } else {
        if (present(marker)) {
            error = tr("The vault file is missing. Nothing was overwritten."); return false;
        }
        if (!save(key, oldRows) || !read(key, rows) || rows != oldRows) {
            error = tr("Vault creation or verification failed. No legacy data was removed."); return false;
        }
    }
    if (oldExists && rows != oldRows) {
        error = tr("Legacy database differs from encrypted vault. No data was removed."); return false;
    }
    if (!QFile::setPermissions(path, ownerOnly) ||
            (!present(marker) && !atomicWrite(marker, QByteArray("1\n")))) {
        error = tr("Cannot secure the vault files. No legacy data was removed."); return false;
    }
    if (oldExists && !QFile::remove(legacy)) {
        error = tr("Cannot remove the verified legacy database. Vault remains locked."); return false;
    }
    // Removal is not guaranteed physical erasure on flash/COW storage.
    clearAccounts(oldRows);
    m_accounts = rows;
    m_key = key;
    m_open = true;
    emit availabilityChanged();
    return true;
}
QVariantList Database::getAccounts() { return m_open ? m_accounts : QVariantList(); }
bool Database::replaceAccounts(const QVariantList &accounts) {
    if (!m_open || !save(m_key, accounts)) return false;
    // A successful atomic commit is the authoritative new state.
    m_accounts = accounts;
    return true;
}
bool Database::restoreAccounts(const QVariantList &accounts) {
    if (!m_open || accounts.isEmpty()) return false;
    QVariantList rows;
    for (const QVariant &entry : accounts) {
        const QVariantMap map = entry.toMap();
        QString secret = map.value(QStringLiteral("secret")).toString().toUpper();
        secret.remove('='); secret.remove(' '); secret.remove('-'); secret.remove('\t');
        bool digitsOk = false, periodOk = false;
        const int digits = map.value(QStringLiteral("digits")).toInt(&digitsOk);
        const int period = map.value(QStringLiteral("period")).toInt(&periodOk);
        if (secret.size() < 8 || secret.contains(QRegExp(QStringLiteral("[^A-Z2-7]"))) ||
                !digitsOk || !periodOk || (digits != 6 && digits != 8) || period < 5 || period > 300)
            return false;
        rows.append(account(rows.size() + 1, map.value(QStringLiteral("issuer")).toString(),
                            map.value(QStringLiteral("name")).toString(), secret, digits, period));
    }
    // One authenticated, atomic write; no deletion of the previous vault first.
    return replaceAccounts(rows);
}
bool Database::addAccount(const QString &issuer, const QString &name, const QString &secret, int digits, int period) {
    if (!m_open) return false;
    int id = 0;
    for (const QVariant &entry : m_accounts) id = qMax(id, entry.toMap().value(QStringLiteral("id")).toInt());
    if (id == std::numeric_limits<int>::max()) return false;
    QVariantList rows = m_accounts;
    rows.append(account(id + 1, issuer, name, secret, digits, period));
    return replaceAccounts(rows);
}
bool Database::updateAccount(int id, const QString &issuer, const QString &name, const QString &secret, int digits, int period) {
    if (!m_open) return false;
    QVariantList rows = m_accounts;
    for (int i = 0; i < rows.size(); ++i) {
        if (rows.at(i).toMap().value(QStringLiteral("id")).toInt() != id) continue;
        rows[i] = account(id, issuer, name, secret, digits, period);
        return replaceAccounts(rows);
    }
    return false;
}
bool Database::deleteAccount(int id) {
    if (!m_open) return false;
    QVariantList rows = m_accounts;
    for (int i = 0; i < rows.size(); ++i) {
        if (rows.at(i).toMap().value(QStringLiteral("id")).toInt() != id) continue;
        rows.removeAt(i);
        return replaceAccounts(rows);
    }
    return false;
}
bool Database::accountExists(const QString &secret) {
    if (!m_open) return false;
    for (const QVariant &entry : m_accounts)
        if (entry.toMap().value(QStringLiteral("secret")).toString() == secret) return true;
    return false;
}

// Additive import: same exact normalized-secret identity for preview and commit.
// A single authenticated write avoids partial import on disk failure.
QVariantMap Database::mergePreview(const QVariantList &accounts, bool commit)
{
    QVariantMap result;
    result["ok"] = false; result["added"] = 0; result["duplicates"] = 0;
    if (!m_open || accounts.isEmpty()) return result;
    auto normal = [](QString secret) {
        secret = secret.toUpper(); secret.remove('='); secret.remove(' '); secret.remove('-'); secret.remove('\t'); return secret;
    };
    QVariantList rows = m_accounts;
    QSet<QString> seen;
    int id = 0, added = 0, duplicates = 0;
    for (const QVariant &entry : rows) {
        const QVariantMap map = entry.toMap();
        seen.insert(normal(map.value("secret").toString()));
        id = qMax(id, map.value("id").toInt());
    }
    for (const QVariant &entry : accounts) {
        const QVariantMap map = entry.toMap();
        const QString secret = normal(map.value("secret").toString());
        bool digitsOk = false, periodOk = false;
        const int digits = map.value("digits").toInt(&digitsOk), period = map.value("period").toInt(&periodOk);
        if (secret.size() < 8 || secret.contains(QRegExp(QStringLiteral("[^A-Z2-7]"))) ||
            !digitsOk || !periodOk || (digits != 6 && digits != 8) || period < 5 || period > 300) return result;
        if (seen.contains(secret)) { ++duplicates; continue; }
        if (id == std::numeric_limits<int>::max()) return result;
        seen.insert(secret);
        rows.append(account(++id, map.value("issuer").toString(), map.value("name").toString(), secret, digits, period));
        ++added;
    }
    if (commit && added && !replaceAccounts(rows)) return result;
    result["ok"] = true; result["added"] = added; result["duplicates"] = duplicates;
    return result;
}
