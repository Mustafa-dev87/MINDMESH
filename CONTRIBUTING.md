# Contributing

1. Keep the native engine independent of Android APIs.
2. Add or update C++ tests for every graph or reasoning behavior change.
3. Validate imported snapshots before mutating the live graph.
4. Never log plaintext vault contents, keys, or sensitive user knowledge.
5. Do not add network permissions or analytics without documenting the data flow and obtaining explicit product approval.
6. Run the native CMake/CTest commands in `README.md` and build the Android app before submitting UI/JNI changes.
