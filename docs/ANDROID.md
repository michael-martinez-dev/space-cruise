# Android build and device evidence

## Toolchain

SFML 3.1.0 commit 8835b6b955c96fa1ad1278a8dae6f05c4143effc; Android Gradle Plugin
8.12.3; Gradle wrapper 8.13; JDK 21; NDK 27.0.12077973; CMake 3.31.6; compile/target
SDK 36; min SDK 24; arm64-v8a. Values are pinned from SFML's 3.1 Android example and
AGP's official compatibility table. API 24 is the **proposed** compatibility floor,
not evidence of an API-24 device pass. Physical-phone acceptance remains OPEN.

Official references reviewed 2026-11-27:
- https://www.sfml-dev.org/tutorials/3.1/getting-started/android/
- https://github.com/SFML/SFML/tree/3.1.0/examples/projects/android
- https://developer.android.com/build/releases/agp-8-12-0-release-notes
- https://developer.android.com/guide/components/activities/activity-lifecycle

Install Android Studio, the named SDK/NDK/CMake components and JDK 21. Set
ANDROID_HOME to the SDK directory (or use `android/local.properties` containing
`sdk.dir=...`, never commit machine-specific paths). Commands from repository root:

```sh
sdkmanager 'platforms;android-36' 'build-tools;36.0.0' 'ndk;27.0.12077973' 'cmake;3.31.6'
cd android
./gradlew :app:assembleDebug -Pprobe
# preserve the probe APK before rebuilding the full game
cp app/build/outputs/apk/debug/app-debug.apk ../SpaceCruise-probe-debug.apk
./gradlew :app:assembleDebug
```

Windows uses `gradlew.bat`. Android Studio on native Windows is the preferred phone
workflow. Put a native Windows checkout under a Windows path; use a separate WSL
checkout for Linux rather than sharing `.cxx`, Gradle caches or CMake build trees
across OSes. Windows/WSL source-sharing performance remains unmeasured.

Probe: `-Pprobe` substitutes only the native entry point, loads the packaged rocket
texture, reports touch events and focus changes, and requires a touch after return.
It is an experiment, not the game. Full game uses exactly the desktop rules target.

## Install the exact APK

Enable Developer options / USB debugging; connect with a data cable. Accept the
phone's USB authorization prompt. Native Windows Platform Tools:

```powershell
adb devices -l
adb install -r .\SpaceCruise-0.2.0-android-debug.apk
adb shell am start -n dev.michaelmartinez.spacecruise/android.app.NativeActivity
adb logcat -c
adb logcat -v threadtime > space-cruise-device.log
```

Stop logging with Ctrl+C. Capture version/device metadata:

```powershell
adb shell getprop ro.product.model
adb shell getprop ro.build.version.release
adb shell getprop ro.build.version.sdk
adb shell dumpsys package dev.michaelmartinez.spacecruise
adb shell dumpsys meminfo dev.michaelmartinez.spacecruise
adb shell dumpsys thermalservice
```

Use USB debugging logs for private review: full logcat may include unrelated device
information. A debug build may support `adb shell run-as dev.michaelmartinez.spacecruise
cat files/space-cruise.save` to inspect its save. Release builds do not grant run-as.
`adb shell am force-stop dev.michaelmartinez.spacecruise` tests process death after
a lifecycle checkpoint; next launch must show Title, preserving best/settings.

Probe and full game currently share package ID for the early experiment. Install
probe first, test, then replace with the full debug APK using `adb install -r`.
Do not try to update debug with release signing; use a separate test device/profile
or explicitly uninstall (which deletes that installation's data). Preserve the
chosen release signing identity for every subsequent release update.

## Short physical checklist (pending)

| Check | Expected result |
| --- | --- |
| Probe texture + touch | Rocket visible; touch relocates it; packaged assets load |
| Probe Home/return | Paused color on return; touch explicitly resumes |
| Full game 15-minute one-thumb session | Menus, steering, repeated speed swipes, pause/replay work with no keyboard |
| Left/right, up/down | Heading changes one bounded step; up immediately speeds up; down respects floor |
| Tiny/diagonal/multifinger/UI drag | No unintended gameplay command; no sticky gesture |
| Home, lock, notification repeated 10 times | Fuel/score/positions frozen; return paused; no time jump |
| Back during play/countdown/death | Pause; explicit Resume required |
| Best score + shake setting, restart process | Both persist; process death returns to Title |
| Clean install then signed APK update | Same release certificate/package; versionCode increases; save retained |
| Tall phone and second aspect ratio | Letterbox correct; HUD/buttons clear of cutouts and system gestures |
| 60/30 FPS comparison and sustained session | Same rule outcomes; record frame times, thermal state, memory/object counts |

Record phone, Android version/API, APK checksum, seed, duration, observations and
failures in PROGRESS.md. No phone results or performance measurements are claimed.
Touch thresholds begin at 32 dp, dominant-axis ratio 1.35, max duration 0.7 seconds.
SFML maps Android Back to Escape. Focus loss/resize/state changes clear gestures.
SFML 3.1 maps ACTION_CANCEL to an ordinary TouchEnded, which would incorrectly
classify a cancelled swipe. A fail-closed, idempotent CMake backend patch clears
native touch state and forwards a reserved impossible finger ID (~0u), consumed
only by our input adapter to clear gesture/button state. No SFML public ABI is
changed. System gesture cancellation remains an explicit device check. Insets use conservative 24/32+ logical
padding; cutout/navigation safety is not proven until the device check.

NDK r27 is configured with `ANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON`; ELF load
segments and APK zip alignment are checked for 16 KB compatibility, in addition
to the ordinary build. This is an artifact check, not a 16 KB device runtime pass.
Reference: https://developer.android.com/guide/practices/page-sizes .
