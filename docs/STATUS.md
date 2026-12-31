# POORIA XR — Status

Last updated: 2026-12-31. This file is the single source of truth;
other docs are scoped. Test counts below are from executed runs in
this repository (see `make test`).

## Implemented and tested

| Area | Evidence |
|---|---|
| Math (vec/quat/mat/pose) | `core/tests` — 87 checks incl. slerp/euler round-trips |
| Sensor fusion (3-DOF) | gyro integration, tilt-only correction, drift accounting |
| Ray casting | sphere/plane/AABB/triangle, nearest-hit |
| Marker encode/decode + homography pose | synthetic axis-aligned + 20° rotated scans, pose recovery |
| Capability detection | fallback/marker/ARCore/OpenXR selection, honest claim strings |
| Stereo VR math | eye offsets, split viewports |
| Sync packets | binary round-trip, CRC rejection, sequence wrap-around, interpolation |
| Scene registry | add/remove/find, visibility, raycast |
| Backend vtable + fallback | independent instances, shutdown frees state; ARCore/ARKit/OpenXR stubs fail loudly |
| OpenXR backend (`core/xr_openxr.c`) | mock-loader test: 132 + 7 checks (lifecycle, frames, swapchains, input, events, failure injection) — **no real runtime/hardware involved** |
| POORIA modules | `Capability` type-checks with pinned `por`; full suite blocked by pre-existing `.por`/`.pooria` import-resolution issue (see below) |
| Examples | 5 headless simulations (currently blocked by the same import issue in this environment) |
| Marker generator | `tools/make_marker.py` (stdlib-only PNG) |

## Built but not device-verified here

- **OpenXR backend** (`core/xr_openxr.c`): `dlopen`-based real
  backend behind the vtable, exercised against the deterministic
  mock loader (`core/tests/mock_openxr_loader.c`) under `make test`
  and ASan/UBSan. **Not run against any real OpenXR runtime or HMD**
  — CI and the dev sandbox have neither. The opt-in device test
  (`core/tests/test_xr_device_openxr.c`, gate
  `POORIA_XR_DEVICE_TEST=1`) is compile-checked in CI but never run
  there. No device compatibility is claimed. See
  [OPENXR.md](OPENXR.md).
- **POORIA suite**: currently **fails in this environment at the base
  commit too** (pre-existing): the pinned `por` resolves bare module
  imports by adding a `.por` extension, but this repo's sources are
  `.pooria` since commit `14df8c5`, so `use "XR"` fails to load. The
  `Capability` module itself type-checks (`por check` OK before and
  after this change) and its logic is unit-tested via the C mirror;
  the full `run_tests.sh` suite needs a harness/import fix that is
  out of scope here. Do not read older "POORIA tests pass" rows as
  current.

- **Android host** (`android/`): Gradle/CMake/Java + JNI. **CI-verified
  build** (run 51290297067, commit `3309d62`): all three jobs green —
  core C tests, POORIA modules + examples, and the Android debug APK
  job, whose in-run verification passed `aapt dump badging` and
  confirmed `libpooriaxr.so` for arm64-v8a, armeabi-v7a, and x86_64
  plus all five scene assets. The debug APK was uploaded as the
  `pooria-xr-debug-<sha>` artifact (86,109 bytes). **Not tested on a
  physical device** — no Realme C75 (or any handset) was available,
  so camera/sensor/GL behaviour on Android 15 is unverified until a
  device run happens. Compatibility is not claimed.

## Not implemented (by design)

- ARCore / ARKit backends — stubs only (see
  [ARCORE_ARKIT.md](ARCORE_ARKIT.md)). OpenXR has a real backend
  behind the vtable but no hardware validation yet (above).
- Android host integration of `XrBackend`/capability probing — the
  host still drives sensors/camera/GL directly (see
  [ANDROID.md](ANDROID.md)).
- Visual-inertial SLAM — investigated in
  [VISUAL_INERTIAL.md](VISUAL_INERTIAL.md); acceptance gate not met.
- Spatial anchors, multiplayer server, iOS — see the respective docs.

## Tracking honesty

The fallback is 3-DOF orientation plus marker-relative pose. It is
not 6-DOF and not SLAM. The OpenXR backend claims positional
tracking only when its runtime chose a positional reference space
and produced position-valid poses — and that path is validated
against a mock loader, not hardware. See [TRACKING.md](TRACKING.md).
