# Upload MINDMESH to GitHub

1. Download and extract `MINDMESH_v1.1.0.zip` on your computer.
2. On GitHub, create a new **empty** repository named `MINDMESH` (do not add a README or license there; they are already included).
3. Open the extracted `MINDMESH` folder and upload its **contents** to the repository root. The `.github/workflows` folder must be included so GitHub Actions can run.
4. Open the repository's **Actions** tab and enable workflows if GitHub asks.
5. Push a commit to `main` (or `master`), or manually run **Android build** from the Actions tab.
6. When the workflow completes successfully, open its run and download the `mindmesh-debug-apk` artifact, unzip it and install the APK.
7. The **Native engine tests** workflow independently builds and runs the C++ test suite.

## Important

Do not upload private signing keystores, passwords, or `keystore.properties` to the repository. If you later configure Play Store or private distribution signing, store signing credentials in GitHub Actions Secrets and keep the keystore backed up securely outside the repository.
