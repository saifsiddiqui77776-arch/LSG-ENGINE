# Fixed Android signing key (Termux)

The Android workflow signs debug and release APKs with one persistent key.
Release packaging is now built in CI (`assembleRelease`, `lsg-release-apk`);
minification, AAB export and player packaging remain Phase 36 tasks. There is
no fallback to a runner-generated debug key. Missing secrets fail before setup
or compilation. Never commit the keystore, encoded keystore or passwords.

## Create the key once on your phone

Run in Termux (outside the repository). No Android build tools are needed:

```sh
pkg install openjdk-17 gh
mkdir -p "$HOME/.lsg-signing"
chmod 700 "$HOME/.lsg-signing"
keytool -genkeypair -v -storetype PKCS12 \
  -keystore "$HOME/.lsg-signing/lsg-android.p12" \
  -alias lsg-android -keyalg RSA -keysize 3072 -validity 10000
chmod 600 "$HOME/.lsg-signing/lsg-android.p12"
```

Enter your identity and a strong password interactively. PKCS12 uses the same
password for the store and key. If the file already exists, reuse it; do not
generate another key. Keep an encrypted backup of this file and its password.

## Add repository secrets

Authenticate `gh` with access to the repository, then run:

```sh
gh auth login
base64 -w 0 "$HOME/.lsg-signing/lsg-android.p12" | gh secret set LSG_KEYSTORE_BASE64 --repo saifsiddiqui77776-arch/LSG-ENGINE
printf '%s' 'lsg-android' | gh secret set LSG_KEY_ALIAS --repo saifsiddiqui77776-arch/LSG-ENGINE
gh secret set LSG_KEYSTORE_PASSWORD --repo saifsiddiqui77776-arch/LSG-ENGINE
gh secret set LSG_KEY_PASSWORD --repo saifsiddiqui77776-arch/LSG-ENGINE
```

The last two commands prompt with hidden input: enter the same password in both.
Do not put passwords in command arguments, chat or tracked files. Alternatively,
add these four names in GitHub → repository Settings → Secrets and variables →
Actions → New repository secret. The base64 value must encode the whole file.

After setting all four secrets, rerun the failed Android workflow, or trigger:

```sh
gh workflow run android.yml --ref fix/android-foundation --repo saifsiddiqui77776-arch/LSG-ENGINE
gh run list --branch fix/android-foundation --limit 3 --json headSha,status,conclusion,name,url
```

CI decodes the file under `runner.temp`, restricts file permissions and removes
it even after failure. Only the APK is uploaded. Both debug and release signing
use `LSG_KEYSTORE_PATH`, `LSG_KEYSTORE_PASSWORD`, `LSG_KEY_ALIAS` and
`LSG_KEY_PASSWORD`; only the workflow needs `LSG_KEYSTORE_BASE64`.

An older APK signed with a random CI debug key cannot be updated with this key:
uninstalling it clears its local app data. Future APKs signed with this same key
can update each other subject to Android's version rules.

## Core and orientation verification

Android pins NDK r29 (`29.0.14206865`) because the current Core uses
floating-point `std::from_chars`, unavailable in the previous default NDK 27.
Gradle installs the pinned NDK on the GitHub runner when needed.
The native app now compiles and links the current `LSGCore` target with PIC;
host tests and benchmarks stay out of the APK. On startup its Core logging call
emits `LogCore: LSGCore successfully linked with Android application` in logcat.
The successful native link verifies the referenced Core symbols at build time;
observing the log and testing both landscape rotations require a device run.
This repair does not start Phase 5 or complete the real-device Core benchmarks.
