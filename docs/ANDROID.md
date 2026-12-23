# Android

POORIA XR targets Android first: minSdk 26, target/compileSdk 35,
NDK 27.2.12479018, CMake 3.22.1, ABIs arm64-v8a + armeabi-v7a +
x86_64 (universal debug APK). The host is framework-only Java — no
AndroidX, no third-party dependencies — matching pooria-mobile's
approach.

## Build

```sh
# Needs: JDK 17, Gradle 8.9, Android SDK platform 35, NDK 27.2.12479018
cd android && gradle :app:assembleDebug
```

In CI, `.github/workflows/ci.yml` installs the SDK via `sdkmanager`
and uploads the debug APK artifact. The Gradle wrapper is not
committed; CI uses `gradle/actions/setup-gradle` to provide the
`gradle` binary, exactly as pooria-mobile does.

## Device support

- **Devices without ARCore certification**: fully supported via the
  marker + orientation fallback. No root, no ADB, no Play Services for
  AR required.
- **Devices with ARCore installed**: capability detection selects
  ARCore, but the shipped binding is still a stub — 6-DOF rendering
  arrives with the ARCore backend milestone
  ([ARCORE_ARKIT.md](ARCORE_ARKIT.md)).
- **Camera permission**: requested at runtime for camera modes only.
  Denial degrades to sensor-only / VR modes with a clear message.
  VR mode needs no camera at all.

## Modes

| Mode | Asset | Tracking |
|---|---|---|
| Viewer | `scene-viewer.json` | orientation only |
| Marker AR | `scene-marker-ar.json` | marker (homography) |
| Mobile VR | `scene-mobile-vr.json` | orientation only, split-screen |
| Edu Game | `scene-edu-game.json` | marker |
| Interactive 3D | `scene-interactive-3d.json` | orientation only |

Scene files use the same JSON format as `examples/*/scene.json`.
