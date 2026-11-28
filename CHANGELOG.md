# Changelog

## 1.1.0
- Fixed: SQLite save left the database connection open.
- Fixed: inferred facts stayed after their premises were deleted.
- Fixed: Compose compile error in `HorizontalDivider`.
- Added: entity editing, name-based relationship picker, scrollable screens, passphrase-encrypted backup, launcher icon, CI workflows.
- Moved app state into a ViewModel with serialized saves.

## 1.0.0 — Source delivery
- Consolidated Android Compose app, JNI bridge, C++20 knowledge graph and reasoning engine.
- Added GitHub Actions workflows for native tests and Android debug/release APK compilation.
- Added repository documentation, security notes, contribution guide, MIT license, and release notes.
- Verified native CMake build and automated test suite in the supplied environment.
- Android SDK/NDK build and physical-device testing remain to be performed by the repository owner or GitHub Actions.

## 0.2.0
- Added Android Compose application shell and encrypted local vault.
- Added entity/relation management, search, sample inference, and potential contradiction review.
