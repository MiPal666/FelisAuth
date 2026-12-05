#include "vaultcrypto.h"
#include <sodium.h>
#include <algorithm>
#include <cstddef>
#include <iterator>

namespace {
constexpr unsigned char Magic[] = {'F','E','L','I','S','A','U',1};
constexpr std::size_t Nonce = sizeof Magic;
constexpr std::size_t Header = Nonce + crypto_aead_xchacha20poly1305_ietf_NPUBBYTES;
constexpr std::size_t Tag = crypto_aead_xchacha20poly1305_ietf_ABYTES;
constexpr std::size_t MaxPlain = 16u * 1024u * 1024u;
static_assert(crypto_aead_xchacha20poly1305_ietf_KEYBYTES == 32, "Unexpected key size");
}

namespace FaVault {
void wipe(Key &key) { sodium_memzero(key.data(), key.size()); }
void wipe(Bytes &bytes) {
    if (!bytes.empty()) sodium_memzero(bytes.data(), bytes.size());
    bytes.clear();
}
bool newKey(Key &key) {
    wipe(key);
    if (sodium_init() < 0) return false;
    randombytes_buf(key.data(), key.size());
    return true;
}
bool seal(const Key &key, const Bytes &plain, Bytes &envelope) {
    if (&plain == &envelope) return false;
    wipe(envelope);
    if (plain.empty() || plain.size() > MaxPlain || sodium_init() < 0) return false;
    envelope.resize(Header + plain.size() + Tag);
    std::copy(std::begin(Magic), std::end(Magic), envelope.begin());
    randombytes_buf(envelope.data() + Nonce, Header - Nonce);
    unsigned long long length = 0;
    const int rc = crypto_aead_xchacha20poly1305_ietf_encrypt(
        envelope.data() + Header, &length, plain.data(), plain.size(),
        envelope.data(), Header, nullptr, envelope.data() + Nonce, key.data());
    if (rc != 0 || length != plain.size() + Tag) { wipe(envelope); return false; }
    return true;
}
bool open(const Key &key, const Bytes &envelope, Bytes &plain) {
    if (&plain == &envelope) return false;
    wipe(plain);
    if (sodium_init() < 0 || envelope.size() <= Header + Tag ||
        envelope.size() > Header + Tag + MaxPlain ||
        !std::equal(std::begin(Magic), std::end(Magic), envelope.begin())) return false;
    plain.resize(envelope.size() - Header - Tag);
    unsigned long long length = 0;
    const int rc = crypto_aead_xchacha20poly1305_ietf_decrypt(
        plain.data(), &length, nullptr, envelope.data() + Header,
        envelope.size() - Header, envelope.data(), Header,
        envelope.data() + Nonce, key.data());
    if (rc != 0 || length != plain.size()) { wipe(plain); return false; }
    return true;
}
}
