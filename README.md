# FelisAuth

![FelisAuth](icons/172x172/harbour-felisauth.png)

A native, offline TOTP authenticator for Sailfish OS. FelisAuth is an independently developed fork of [SailAuth](https://github.com/kapitaali/harbour-sailauth) by Teppo Saari (kapitaali).

## Screenshots

<p>
  <img src="screenshots/accounts.png" alt="Account list with live TOTP codes and countdowns" width="240">
  <img src="screenshots/settings.png" alt="Security and import/export settings" width="240">
</p>

Screenshots show demonstration accounts only.

## Features

- PIN-protected encrypted local vault; mandatory 6–12-digit PIN, automatic and manual locking, PIN change and destructive reset.
- Live one-time codes, per-account countdowns, instant search, sorting and optional copy sound.
- Manual entry, camera QR scanning with review before saving, and QR export of individual accounts.
- Import OTP URI text and compatible JSON exports; encrypted SailAuth/FelisAuth files are also supported.
- Import can add new accounts (duplicates skipped) or replace the entire vault after explicit confirmation. Full plaintext replacement requires OTP URI text.
- Export all or selected accounts as encrypted `.enc` files or plaintext `otpauth://` `.txt` files to a chosen directory.
- Native Sailfish Silica dialogs, English and Czech UI, and a cover displaying only the app icon and lock state.

Supported TOTP parameters: HMAC-SHA1, 6 or 8 digits, periods from 5 to 300 seconds. HOTP, Steam and SHA256/SHA512 TOTP are not supported. Other authenticator formats may contain unsupported entries; check import results and verify codes before switching authenticators.

## Install via Harpoon

Open [Harpoon](https://github.com/JuhaniLehtimaeki/Harpoon), choose **Scan QR code** and scan the code below to add the application and receive future updates from GitHub Releases. Alternatively, add the [repository URL](https://github.com/MiPal666/FelisAuth) manually.

<img src="docs/harpoon-qr.svg" alt="Harpoon QR code for FelisAuth" width="222">

## Installation and use

The development target is SailfishOS-5.1.0.11-aarch64. The app has been exercised on Jolla Phone 2026 (SFOS 5.2). Other architectures and OS versions have not been verified for this fork.

Install an appropriate RPM from [GitHub Releases](https://github.com/MiPal666/FelisAuth/releases) once available, or build from source. For manual installation, transfer the RPM to the phone and run `devel-su -c 'rpm -Uvh /path/to/harbour-felisauth.rpm'` (replace the path with the actual filename).

On first launch, create and confirm a PIN (6–12 digits). Existing six-digit PINs remain valid. Before downgrading to 1.0.0, change a longer PIN back to six digits and verify it by locking and unlocking; keep a tested encrypted export. Open the main pull-down menu to add an account manually, scan a QR code or import accounts. Tap a code to copy it; long-press an account to edit, show its QR code or delete it. Settings provides auto-lock, PIN change, sound and import/export.

**Keep an encrypted export of all accounts and save its passphrase independently.** The app PIN is not the export passphrase. If you forget the PIN, reset deletes the local vault; create a new PIN and restore the accounts from an export. Uninstalling alone may retain app data and Sailfish Secrets; use reset before permanent removal if you intend to delete your local vault. Exported files are not removed by reset or uninstall.

Plaintext files and account QR codes contain the actual TOTP secrets, not just temporary codes. Treat them like passwords. After moving accounts, verify that codes match before deleting the original authenticator or export.

## Build from source

```sh
git clone https://github.com/MiPal666/FelisAuth.git
cd FelisAuth
sfdk -c target=SailfishOS-5.1.0.11-aarch64 -c no-fix-version build
```

Requires the Sailfish SDK with the target installed, Qt 5.6-compatible APIs, Sailfish Silica, Sailfish Secrets, QtMultimedia, OpenSSL and system QR decoding service. The RPM spec builds the vendored libsodium source statically without fetching dependencies from the network. The package is generated under `RPMS/`. Version and release are controlled by the RPM spec.

For synthetic crypto checks on a test device: `/usr/bin/harbour-felisauth --crypto-self-test`. See `tests/` for the TOTP, importer and backup test sources and their build recipes. These tests are not a security certification.

## Privacy and security

No cloud account, telemetry or network access permission is requested by the app. See [PRIVACY.md](PRIVACY.md), [SECURITY.md](SECURITY.md) and [SECURITY-NOTES.md](SECURITY-NOTES.md) for the architecture, limitations and vulnerability reporting.

## Credits and license

Created by Michal with the assistance of Klára (AI). Based on SailAuth by Teppo Saari (kapitaali); original authorship, notices and Git history are retained. The app is licensed under [GPL-3.0-only](LICENSE). It includes libsodium (ISC; license in the vendored source archive and installed RPM) and QRCode for JavaScript by Kazuhiko Arase ([MIT](LICENSE.qrcode)).

Part of the [Felis application family](https://apps.feliscatus.cz).
