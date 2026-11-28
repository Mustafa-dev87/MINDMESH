# MINDMESH — Android Knowledge Graph

Offline-first Android knowledge workspace: entities, directed relationships, one explainable inference rule and potential-conflict review. Kotlin + Jetpack Compose UI over a C++20 engine (JNI).

## Features
- Add, edit and delete entities; pick relationship endpoints by name; delete relationships.
- Search by name, type, relationship or source.
- Rule: `WORKS_AT` + `LOCATED_IN` ⇒ `WORKS_IN`. Inferred facts are removed when their premises are deleted.
- Potential-conflict review for single-value predicates.
- Vault encrypted with AES-256-GCM (Android Keystore key). No Internet permission.
- Passphrase-protected backup export/import (PBKDF2-HMAC-SHA256 + AES-256-GCM).

## Build the APK
Push to GitHub: the **Android build** workflow runs the unit tests, builds the debug APK and uploads it as the `mindmesh-debug-apk` artifact.

Locally: Android Studio, JDK 17, SDK Platform 35, Build Tools 35.0.0, NDK 27.2.12479018, CMake 3.22.1, Gradle 8.9 (no wrapper is included). Run the `app` configuration on Android 8.0+.

Each CI run may sign the debug APK with a different key. Installing a newer one can require uninstalling the old one, which deletes the vault: **export a backup first**. A stable release signing key solves this.

## Native engine tests
```bash
cmake -S . -B build -DMINDMESH_ENABLE_SANITIZERS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```
Needs a C++20 compiler and SQLite development files. The desktop CLI's SQLite files are not encrypted.

## Limitations
No app lock, cloud sync, graph canvas, relationship editing, release signing or independent security audit. The UI is English only.
