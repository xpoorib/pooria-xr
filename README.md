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
otherwise. There is now a real OpenXR backend
(`core/xr_openxr.c`, dynamically loaded loader behind the backend
vtable) — but it is validated against a deterministic **mock**
loader in CI only, has **not** run on any real runtime/HMD, and
claims positional tracking only when a runtime actually reports a
positional reference space with position-valid poses. ARCore/ARKit
remain loud-failing stubs. See [docs/TRACKING.md](docs/TRACKING.md)
and [docs/OPENXR.md](docs/OPENXR.md) for the full contract.

## What's inside

| Layer | Path | Contents |
|---|---|---|
| POORIA modules | `modules/` | `XR`, `Sensor`, `Marker`, `Ray`, `VR`, `Sync`, `Scene`, `Capability` — pure POORIA (compiler suite currently blocked by an import issue — see Status) |
| Portable core | `core/` | C11 math, sensor fusion, raycasting, marker detection + homography pose, capability detection, stereo, sync, scene, backend vtable, OpenXR backend (mock-validated) |
| Android host | `android/` | Java + OpenGL ES 2.0, Camera2, SensorManager, JNI — framework-only, no AndroidX |
| Examples | `examples/` | Viewer, Marker AR, Mobile VR, Edu Game, Interactive 3D — headless simulations (see Status) |

## Quick start

```sh
make test        # C core tests (incl. mock OpenXR backend) + POORIA tests
make device-test # REAL OpenXR device test (opt-in; needs a real runtime)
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
Realme C75 compatibility is not claimed until a device run. The
OpenXR backend is likewise mock-validated only (no real runtime/HMD
yet; see [docs/OPENXR.md](docs/OPENXR.md)). ARCore/ARKit bindings and
visual-inertial SLAM are documented milestones, not features. Note:
the POORIA suite currently fails at the base commit in this
environment (module-import resolution vs `.pooria` names — see
[docs/STATUS.md](docs/STATUS.md)); the C core + mock OpenXR tests
are green. See [docs/STATUS.md](docs/STATUS.md).

## License

MIT — see [LICENSE](LICENSE). The POORIA compiler/VM is fetched from
[xpoorib/pooria-language](https://github.com/xpoorib/pooria-language)
at a pinned commit and is not vendored here.
