# LSG ENGINE — Android App Icon Assets

Approved LSG ENGINE logo assets for the Android app.

## Included
- `branding/LSG_ENGINE_Logo_Master.png` — approved master logo.
- Android legacy launcher icons in `mipmap-mdpi`, `mipmap-hdpi`,
  `mipmap-xhdpi`, `mipmap-xxhdpi`, and `mipmap-xxxhdpi`.
- Adaptive icon XML for Android 8.0+.
- Adaptive foreground artwork and background color resource.

## Install
1. Copy this pack's `app/src/main/res/` contents into your project's
   `app/src/main/res/` directory, merging folders.
2. In `app/src/main/AndroidManifest.xml`, set on the `<application>` element:

   `android:icon="@mipmap/ic_launcher"`

   `android:roundIcon="@mipmap/ic_launcher_round"`

3. Keep your application ID as `com.lsg.engine`.
4. Build and install the APK to check the launcher icon.

This pack contains icon assets only. It does not modify source code, package
name, signing settings, or build configuration. If a color resource with the
same name already exists, merge it rather than duplicating it.
