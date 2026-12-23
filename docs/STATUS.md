# POORIA XR — Status

Last updated: 2026-12-23. This file is the single source of truth;
other docs are scoped. Test counts below are from executed runs in
this repository (see `make test`).

## Implemented and tested

| Area | Evidence |
|---|---|
| Math (vec/quat/mat/pose) | `core/tests` — 69 checks incl. slerp/euler round-trips |
| Sensor fusion (3-DOF) | gyro integration, tilt-only correction, drift accounting |
| Ray casting | sphere/plane/AABB/triangle, nearest-hit |
| Marker encode/decode + homography pose | synthetic axis-aligned + 20° rotated scans, pose recovery |
| Capability detection | fallback/marker/ARCore/OpenXR selection, honest claim strings |
| Stereo VR math | eye offsets, split viewports |
| Sync packets | binary round-trip, CRC rejection, sequence wrap-around, interpolation |
| Scene registry | add/remove/find, visibility, raycast |
| Backend vtable + fallback | ARCore/OpenXR/ARKit stubs fail loudly |
| POORIA modules | `por check` on all 8 modules; 5 test programs print `ALL OK` |
| Examples | 5 runnable headless simulations |
| Marker generator | `tools/make_marker.py` (stdlib-only PNG) |

## Built but not device-verified here

- **Android host** (`android/`): Gradle/CMake/Java + JNI. Compiles
  in CI (`.github/workflows/ci.yml` android-build job) and produces
  a debug APK artifact. No physical device was available in the
  development sandbox, so on-device camera/sensor behaviour is
  verified by CI compilation only — not by a device run.

## Not implemented (by design)

- ARCore / OpenXR / ARKit backends — stubs only (see
  [OPENXR.md](OPENXR.md), [ARCORE_ARKIT.md](ARCORE_ARKIT.md)).
- Visual-inertial SLAM — investigated in
  [VISUAL_INERTIAL.md](VISUAL_INERTIAL.md); acceptance gate not met.
- Spatial anchors, multiplayer server, iOS — see the respective docs.

## Tracking honesty

The fallback is 3-DOF orientation plus marker-relative pose. It is
not 6-DOF and not SLAM. See [TRACKING.md](TRACKING.md).
