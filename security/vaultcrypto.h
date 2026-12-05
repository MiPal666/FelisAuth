#ifndef FELISAUTH_VAULTCRYPTO_H
#define FELISAUTH_VAULTCRYPTO_H

#include <array>
#include <vector>

namespace FaVault {
using Bytes = std::vector<unsigned char>;
using Key = std::array<unsigned char, 32>;

// Envelope v1: authenticated magic, random 24-byte nonce, ciphertext + tag.
// This layer never performs disk I/O or reads real accounts.
bool newKey(Key &key);
bool seal(const Key &key, const Bytes &plain, Bytes &envelope);
bool open(const Key &key, const Bytes &envelope, Bytes &plain);
void wipe(Key &key);
void wipe(Bytes &bytes);
}
#endif
