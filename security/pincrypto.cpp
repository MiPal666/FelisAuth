#include "pincrypto.h"
#include <sodium.h>
#include <algorithm>
#include <cstring>
namespace FnpPin {
namespace {
// Fixed parameters for format v1. Future changes require a new version.
constexpr unsigned long long Ops = 3;
constexpr size_t Mem = 64u * 1024u * 1024u;
constexpr size_t MaxPlain = 65536;
constexpr unsigned char Magic[] = {'F','N','P','P','I','N',0,1};
constexpr size_t SaltOffset = sizeof Magic;
constexpr size_t NonceOffset = SaltOffset + crypto_pwhash_SALTBYTES;
constexpr size_t Header = NonceOffset + crypto_aead_xchacha20poly1305_ietf_NPUBBYTES;
constexpr size_t Tag = crypto_aead_xchacha20poly1305_ietf_ABYTES;
using Key = std::array<unsigned char, crypto_aead_xchacha20poly1305_ietf_KEYBYTES>;
bool derive(const std::string &pin, const Pepper &pepper, const unsigned char *salt, Key &key) {
    if (!validPin(pin) || sodium_init() < 0) return false;
    unsigned char input[32] = {};
    // Keyed hash combines device-protected random secret and bounded numeric PIN.
    const unsigned char domain[] = "FelisAuth/PIN/v1";
    crypto_generichash_state state;
    if (crypto_generichash_init(&state, pepper.data(), pepper.size(), sizeof input) != 0) return false;
    crypto_generichash_update(&state, domain, sizeof domain - 1);
    crypto_generichash_update(&state, reinterpret_cast<const unsigned char *>(pin.data()), pin.size());
    const int hashResult = crypto_generichash_final(&state, input, sizeof input);
    sodium_memzero(&state, sizeof state);
    const int rc = hashResult == 0 ? crypto_pwhash(key.data(), key.size(), reinterpret_cast<const char *>(input), sizeof input, salt, Ops, Mem, crypto_pwhash_ALG_ARGON2ID13) : -1;
    sodium_memzero(input, sizeof input);
    if (rc != 0) sodium_memzero(key.data(), key.size());
    return rc == 0;
}
}
bool validPin(const std::string &pin) {
    return pin.size() >= 6 && pin.size() <= 12 && std::all_of(pin.begin(), pin.end(), [](char c){ return c >= '0' && c <= '9'; });
}
void wipe(Bytes &data) { if (!data.empty()) sodium_memzero(data.data(), data.size()); data.clear(); }
void wipe(Pepper &data) { sodium_memzero(data.data(), data.size()); }
bool newPepper(Pepper &out) { wipe(out); if (sodium_init() < 0) return false; randombytes_buf(out.data(), out.size()); return true; }
bool seal(const std::string &pin, const Pepper &pepper, const Bytes &plain, Bytes &envelope) {
    if (&plain == &envelope) return false;
    wipe(envelope);
    if (plain.empty() || plain.size() > MaxPlain || !validPin(pin) || sodium_init() < 0) return false;
    envelope.resize(Header + plain.size() + Tag);
    std::copy(Magic, Magic + sizeof Magic, envelope.begin());
    randombytes_buf(envelope.data() + SaltOffset, crypto_pwhash_SALTBYTES);
    randombytes_buf(envelope.data() + NonceOffset, crypto_aead_xchacha20poly1305_ietf_NPUBBYTES);
    Key key{};
    if (!derive(pin, pepper, envelope.data() + SaltOffset, key)) { wipe(envelope); return false; }
    unsigned long long length = 0;
    const int rc = crypto_aead_xchacha20poly1305_ietf_encrypt(envelope.data() + Header, &length, plain.data(), plain.size(), envelope.data(), Header, nullptr, envelope.data() + NonceOffset, key.data());
    sodium_memzero(key.data(), key.size());
    if (rc != 0 || length != plain.size() + Tag) { wipe(envelope); return false; }
    return true;
}
bool open(const std::string &pin, const Pepper &pepper, const Bytes &envelope, Bytes &plain) {
    if (&envelope == &plain) return false;
    wipe(plain);
    if (!validPin(pin) || envelope.size() <= Header + Tag || envelope.size() > Header + Tag + MaxPlain || !std::equal(Magic, Magic + sizeof Magic, envelope.begin())) return false;
    Key key{};
    if (!derive(pin, pepper, envelope.data() + SaltOffset, key)) return false;
    plain.resize(envelope.size() - Header - Tag);
    unsigned long long length = 0;
    const int rc = crypto_aead_xchacha20poly1305_ietf_decrypt(plain.data(), &length, nullptr, envelope.data() + Header, envelope.size() - Header, envelope.data(), Header, envelope.data() + NonceOffset, key.data());
    sodium_memzero(key.data(), key.size());
    if (rc != 0 || length != plain.size()) { wipe(plain); return false; }
    return true;
}
}
