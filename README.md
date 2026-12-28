# POORIA XR

The official extended reality framework for POORIA. Built first for
Android devices — **including devices without ARCore certification** —
using live camera rendering, device sensors, and printed-marker
tracking. No root access, no ADB, and no ARCore required for the
fallback modes.

```pooria
use "../../modules/XR".
use "../../modules/Marker".

let state as MarkerState be Marker.make_state(42).
set state to Marker.update(state, 42, 2, 2).   # lock after 2 sightings
print("locked: " + to_text(state.locked)).
```

## Honest tracking

The fallback provides **3-DOF orientation** plus **marker-relative
pose while the marker is visible**. It does **not** provide
6-DOF positional tracking or SLAM, and this repository never claims
otherwise. ARCore and OpenXR backends are interfaces with loud-failing
stubs until real SDKs are linked — see
[docs/TRACKING.md](docs/TRACKING.md) for the full contract.

## What's inside

| Layer | Path | Contents |
|---|---|---|
| POORIA modules | `modules/` | `XR`, `Sensor`, `Marker`, `Ray`, `VR`, `Sync`, `Scene`, `Capability` — pure POORIA, tested with the real compiler |
| Portable core | `core/` | C11 math, sensor fusion, raycasting, marker detection + homography pose, capability detection, stereo, sync, scene, backend vtable |
| Android host | `android/` | Java + OpenGL ES 2.0, Camera2, SensorManager, JNI — framework-only, no AndroidX |
| Examples | `examples/` | Viewer, Marker AR, Mobile VR, Edu Game, Interactive 3D — each runnable headless |

## Quick start

```sh
make test        # C core tests + POORIA module/example tests
make marker      # generate a sample marker (id 42)
cd android && gradle :app:assembleDebug   # needs Android SDK/NDK
```

Run an example without any device:

```sh
POR_BIN=./third_party/pooria-language/por por run examples/marker-ar/main.pooria
```

## Documentation

- [Architecture](docs/ARCHITECTURE.md) · [Tracking contract](docs/TRACKING.md)
- [Capability detection](docs/CAPABILITIES.md) · [Android](docs/ANDROID.md)
- [OpenXR](docs/OPENXR.md) · [ARCore / ARKit](docs/ARCORE_ARKIT.md)
- [Visual-inertial milestone](docs/VISUAL_INERTIAL.md)
- [Privacy](docs/PRIVACY.md) · [Performance](docs/PERFORMANCE.md)
- [Multiplayer](docs/MULTIPLAYER.md) · [VR](docs/VR.md)
- [POORIA integration](docs/POORIA_INTEGRATION.md) · [Status](docs/STATUS.md)

## Status

MVP: ARCore-independent marker + orientation AR, split-screen mobile
VR, and the POORIA logic layer — all tested (`make test`). The Android
debug APK is built and verified in CI (aapt badging + native libs for
arm64-v8a, armeabi-v7a, x86_64) and uploaded as a workflow artifact;
it has **not** been tested on a physical device, so Android 15 /
Realme C75 compatibility is not claimed until a device run. ARCore/
OpenXR/ARKit bindings and visual-inertial SLAM are documented
milestones, not features. See [docs/STATUS.md](docs/STATUS.md).

## License

MIT — see [LICENSE](LICENSE). The POORIA compiler/VM is fetched from
[xpoorib/pooria-language](https://github.com/xpoorib/pooria-language)
at a pinned commit and is not vendored here.
