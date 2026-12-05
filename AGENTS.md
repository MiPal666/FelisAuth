# FelisAuth development guidelines

FelisAuth is an offline, PIN-protected TOTP authenticator for Sailfish OS, forked from SailAuth by Teppo Saari. Read README.md and SECURITY-NOTES.md before changes.

- Work in a dedicated local branch; do not push or publish without explicit owner approval. Preserve upstream attribution and license notices.
- Build with `sfdk -c target=SailfishOS-5.1.0.11-aarch64 -c no-fix-version build`. Keep RPM spec Version/Release authoritative. Clean generated artifacts before switching target. Do not claim other architectures have been tested without evidence.
- Keep Sailjail enabled and permissions minimal. No Internet permission, analytics, crash-report uploads or persistent sensitive diagnostics.
- Never commit actual TOTP seeds, real exports, PINs, tokens, private keys, logs, local configuration or build output. Use synthetic fixtures only. Do not change vault/envelope formats without migration and compatibility tests.
- All import paths must preserve supported TOTP parameters; reject unsupported values, never silently default explicitly invalid values. Replacement must validate the entire source and commit atomically after confirmation.
- Retain mandatory PIN, automatic locking, clipboard behavior and clearing of sensitive UI state. Do not weaken protections for UI convenience. Favor native Silica dialogs and controls; keep Czech and English translations consistent.
- Tests: see `tests/` and the on-device `--crypto-self-test`. Verify relevant target compilation and on-device behavior; distinguish automated/static checks from practical QA and independent review.
- Source layout: `src/` backend, `security/` crypto/key management, `qml/` UI, `rpm/` packaging, `translations/`, `icons/`, `third_party/` vendored source. Generated libsodium build tree is ignored.
