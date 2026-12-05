# Privacy policy — FelisAuth

Last updated: 5 December 2026.

FelisAuth is a local TOTP authenticator for Sailfish OS. This policy covers the app, not the operating system, distribution store, browser or other apps.

## What the app handles

- Account labels, issuers, Base32 TOTP secrets, digits and periods are stored in the encrypted vault (`felisauth.vault`) in the private app data directory. They are decrypted for use while the vault is unlocked.
- The PIN-protected vault key and its associated pepper are stored through Sailfish Secrets. PIN retry settings, key-slot selection, vault/reset markers and preferences are stored locally. The PIN is not stored as plaintext.
- Scanning uses the camera and local system QR decoding service (`org.amberapi.zxing`). Captures are written to the private cache and normally deleted after reading; abandoned matching captures are cleaned on startup. A crash, filesystem failure or the system camera service may retain data.
- Tapping a code places it on the system clipboard. The app clears a copied value after 30 seconds or on explicit/device locking or normal exit if the value is still present. Background auto-lock alone preserves the short copy window. Clipboard history and other apps may retain copies.
- Files selected for import are processed locally. Exports are created in a directory you choose. Plaintext exports and displayed QR codes contain the account secrets. Encrypted exports use a separate passphrase. External storage, backup or sync tools may copy the files you create.

## Permissions and communication

| Sailjail permission | Purpose |
| --- | --- |
| Secrets | Device-protected storage of the wrapped vault key |
| Camera | QR capture and local scanning |
| UserDirs | User-selected imports and exports |
| Audio | Optional copy confirmation sound |

The app does not request Internet permission or implement a cloud account, telemetry or analytics. About-page links open the external browser when chosen. Local system services are used for locking, Secrets, QR decoding, clipboard and sound. Normal system/runtime diagnostic messages may still exist; the app no longer maintains a persistent development log and does not intentionally log secret values or decoded QR contents.

## Control and removal

You can export, edit, or delete accounts and reset the local vault. Reset does not delete exported files. Sailfish OS may retain app data or Secrets entries after uninstall; use the in-app reset first if you intend to remove the vault, and manage any external copies separately. File deletion and memory clearing do not guarantee physical erasure from flash storage, backups, or system buffers.

The project has no account server or remote copy of your vault. Privacy questions can be raised via the [project repository](https://github.com/MiPal666/FelisAuth); never include real secrets or sensitive exports in a public issue.
