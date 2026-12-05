#include "secretsprobe.h"
#include <Secrets/secret.h>
#include <Secrets/storesecretrequest.h>
#include <Secrets/storedsecretrequest.h>
#include <Secrets/deletesecretrequest.h>
#include <QByteArray>

using namespace Sailfish::Secrets;
namespace {
Secret::Identifier probeId() {
    return Secret::Identifier(QStringLiteral("FelisAuth/development-probe-v1"), QString(),
                              QStringLiteral("org.sailfishos.secrets.plugin.storage.sqlite"));
}
// Deliberately public synthetic fixture; no real PIN, key or account data.
const QByteArray fixture("FelisAuth synthetic Secrets probe v1");
}

void SecretsProbe::report(bool busy, const QString &status) {
    m_busy = busy;
    m_status = status;
    emit changed();
}
void SecretsProbe::store() {
    if (m_busy) return;
    report(true, QStringLiteral("STORE pending"));
    auto *r = new StoreSecretRequest(this);
    r->setManager(&m_manager);
    Secret s(probeId());
    s.setType(Secret::TypeBlob);
    s.setData(fixture);
    r->setSecretStorageType(StoreSecretRequest::StandaloneDeviceLockSecret);
    r->setDeviceLockUnlockSemantic(SecretManager::DeviceLockKeepUnlocked);
    r->setAccessControlMode(SecretManager::OwnerOnlyMode);
    r->setEncryptionPluginName(QStringLiteral("org.sailfishos.secrets.plugin.encryption.openssl"));
    r->setUserInteractionMode(SecretManager::SystemInteraction);
    r->setSecret(s);
    connect(r, &Request::statusChanged, this, [this,r]() {
        if (r->status() != Request::Finished) return;
        const auto result = r->result();
        if (result.code() == Result::Succeeded) report(false, QStringLiteral("STORE OK"));
        else report(false, QStringLiteral("STORE failed (error %1): %2").arg(int(result.errorCode())).arg(result.errorMessage()));
        r->deleteLater();
    });
    r->startRequest();
}
void SecretsProbe::read() {
    if (m_busy) return;
    report(true, QStringLiteral("READ pending"));
    auto *r = new StoredSecretRequest(this);
    r->setManager(&m_manager);
    r->setIdentifier(probeId());
    r->setUserInteractionMode(SecretManager::SystemInteraction);
    connect(r, &Request::statusChanged, this, [this,r]() {
        if (r->status() != Request::Finished) return;
        const auto result = r->result();
        if (result.code() == Result::Succeeded) {
            report(false, r->secret().data() == fixture ? QStringLiteral("READ OK (exact match)") : QStringLiteral("READ failed (mismatch)"));
        } else if (result.errorCode() == Result::InvalidSecretError) {
            report(false, QStringLiteral("READ: no probe stored"));
        } else report(false, QStringLiteral("READ failed (error %1): %2").arg(int(result.errorCode())).arg(result.errorMessage()));
        r->deleteLater();
    });
    r->startRequest();
}
void SecretsProbe::remove() {
    if (m_busy) return;
    report(true, QStringLiteral("DELETE pending"));
    auto *r = new DeleteSecretRequest(this);
    r->setManager(&m_manager);
    r->setIdentifier(probeId());
    r->setUserInteractionMode(SecretManager::SystemInteraction);
    connect(r, &Request::statusChanged, this, [this,r]() {
        if (r->status() != Request::Finished) return;
        const auto result = r->result();
        if (result.code() == Result::Succeeded) report(false, QStringLiteral("DELETE OK"));
        else if (result.errorCode() == Result::InvalidSecretError) report(false, QStringLiteral("DELETE: no probe stored"));
        else report(false, QStringLiteral("DELETE failed (error %1): %2").arg(int(result.errorCode())).arg(result.errorMessage()));
        r->deleteLater();
    });
    r->startRequest();
}
