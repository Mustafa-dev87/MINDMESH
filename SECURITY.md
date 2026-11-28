# MINDMESH Android security notes — 1.1.0

## Implemented controls
- No Internet permission is declared.
- `android:allowBackup="false"` disables Android app backup for this application.
- Cleartext traffic is disabled in the manifest.
- Knowledge snapshot is encrypted with AES-256-GCM using a key generated in Android Keystore.
- GCM authentication is verified before decrypted bytes are passed to the graph restore routine.
- Vault format magic/version and file-size bounds are checked before decryption/parsing.
- Writes use a temporary file and atomic replacement where supported.
- Snapshot restore validates limits, duplicate identifiers, endpoint references, field lengths, and confidence range before clearing the active graph.
- If decryption or restore fails at startup, editing is locked to avoid overwriting the unreadable vault.

- Optional backups are encrypted with AES-256-GCM using a PBKDF2-HMAC-SHA256 key (600,000 iterations) from a passphrase of at least 8 characters.

## Known limitations
- No biometric prompt or app lock.
- A forgotten backup passphrase cannot be recovered; uninstalling without a backup loses the vault.
- No independent security review, penetration test or release signing.
- The graph is serialized in memory before encryption; intended for modest datasets (32 MB limit).

## Operational guidance
Do not store highly sensitive or regulated information. Test restoring a backup before relying on it.
