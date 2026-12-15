# FelisAuth — security notes

## Vault and PIN

- Vault contents are authenticated and encrypted with XChaCha20-Poly1305 (libsodium), using a random 256-bit vault key and a fresh random nonce for every encryption.
- PIN wrapping uses Argon2id (3 operations, 64 MiB), a random salt, a random nonce, and a keyed BLAKE2b prehash incorporating a random 256-bit pepper and application domain. The wrapped key and pepper are stored together using Sailfish Secrets, with standalone device-lock storage, OwnerOnlyMode and DeviceLockKeepUnlocked.
- A 6–12-digit PIN is mandatory; existing six-digit PINs remain valid without migration. Longer PINs are not accepted by 1.0.0; change back to six digits and verify unlock before downgrading. Incorrect attempts introduce increasing delays (2–60 seconds), with retry state atomically persisted locally before decryption. Within a process the delay is monotonic; restarting after a failed attempt reapplies the bounded delay. PIN changes verify an alternate Secrets slot before switching the active slot and then attempt cleanup of the previous slot. A reset marker prevents incomplete destructive resets from silently creating an empty vault.
- Writes use QSaveFile with direct-write fallback disabled, owner-only permissions and an application lock. Legacy FelisAuth SQLite migration verifies the encrypted replacement before removing the old database. It does not import the separate SailAuth database automatically.
- Locking removes application-held keys and account data on a best-effort basis, clears sensitive forms, and disables new copies. Unlock requires known display and device-lock state; failures in monitoring lock the vault. The list model no longer advertises the seed as a QML role. Display off/device lock and configurable background timeout are monitored; a manual lock is available. The cover has no account details or codes.

## Transfer formats

- Encrypted `.enc` exports retain the SailAuth v1 envelope identifier for interoperability. They use AES-256-GCM, PBKDF2-HMAC-SHA256 (600,000 iterations for new exports; the existing v1 reader retains the previous accepted range for interoperability), random salt and IV, and authenticated header fields. Use a strong separate passphrase; the export does not depend on the app PIN or device Secrets store.
- Plaintext exports and QR codes disclose the actual shared TOTP seeds. Export files are created with owner-only permissions where supported; external tools and destination filesystems may not preserve those protections.
- Additive import validates supported parameters and skips recognized invalid/unsupported entries and duplicates, reporting counts. Duplicate identity is the normalized shared secret. Full replacement validates the source and commits atomically after explicit confirmation; invalid entries are rejected rather than silently converted. Plain replacement requires OTP URI text, not arbitrary JSON.
- Supported TOTP: SHA1, six or eight digits, 5–300 seconds. Verify codes independently before migrating; JSON import recognizes common formats but is not a universal parser. The ordinary file import limit is 16 MiB, encrypted envelope import limit 32 MiB, and encrypted vault plaintext limit 16 MiB.

## Limitations

- Six-digit PINs have limited entropy; a randomly chosen longer PIN provides more entropy. The pepper is stored with the wrapped key; if an attacker obtains that complete decrypted Secrets record and vault, offline PIN guessing is possible. Local delays do not prevent this and depend on local settings; a privileged or same-user attacker able to delete or roll back that state is outside the protection of this local counter. The old wrapped key may remain if cleanup fails or a PIN change is interrupted.
- Qt implicit sharing, QML, JSON, crypto libraries, input methods, clipboard services and QR system services can retain copies. Memory clearing is best effort, not a guarantee of zeroization. No protection is claimed against root, a compromised OS, malicious keyboards, screen capture, or external clipboard history.
- QR capture uses a private cache file; late camera callbacks and delayed cleanup remove generation-specific files. Stale files may still remain after crashes or failed deletion. Clipboard expiry is rechecked on resume; a suspended or terminated process cannot guarantee timely clearing. Deletion of files (including reset and legacy migration) does not guarantee physical erasure on flash media. Backups and exported files are not erased by reset.
- Atomic replacement protects normal write failures but does not prevent all storage failure, rollback, external file modification or data loss. Keep tested encrypted exports off the phone. Uninstall may leave local vault data and Sailfish Secrets intact.

## Verification

Development included source review and practical on-device QA for PIN creation, unlock, locking, key rotation, reset, import/export/restore and clipboard behavior. The source review of 0.2.0-3 identified import parameter coercion, diagnostics, capture cleanup, buffer cleanup, import bounds and signed Base32 arithmetic as hardening targets. Version 0.2.0-4 addresses these; the maintainer reported all 11 targeted QA checks passing, and the synthetic crypto self-test passed all 15 checks on Jolla. Release 1.0.0-1 carries these code changes forward without further functional changes. Version 1.0.1 adds optional longer PINs, atomic retry state, fail-closed device-lock monitoring, reduced QML exposure, QR and clipboard cleanup, stronger backup KDF and ELF hardening. Candidate QA and limitations are documented in MAINTENANCE-1.0.1.md. This is an internal review, not an independent audit or certification.

Vendored archive: `third_party/libsodium-1.0.22-stable.tar.gz`; SHA-256 of the reviewed local copy: `648073d4c7dc1b174e8aab32b40ae35a2136ef0b6b4ac69f627bd1f84feb4138`. The maintainer verified this archive using the original Minisign signature and the upstream public key documented at <https://doc.libsodium.org/installation>. Both signature and comment signature verification succeeded (trusted timestamp: 1795566926).

To repeat the verification, from the repository root:

```sh
minisign -Vm third_party/libsodium-1.0.22-stable.tar.gz -x third_party/libsodium-1.0.22-stable.tar.gz.minisig -P RWQf6LRCGA9i53mlYecO4IzT51TGPpvWucNSCh1CBM0QTaLn73Y7GFO3
```
