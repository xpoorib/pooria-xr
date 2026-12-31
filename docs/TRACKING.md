# Tracking honesty contract

This document is normative for POORIA XR. Any feature, screenshot, or
release note that contradicts it is a bug.

## What the shipped fallback actually provides

The ARCore-independent fallback uses a camera and motion sensors
(accelerometer, gyroscope, fused rotation vector). It provides:

- **3-DOF orientation** — yaw, pitch, roll from the rotation-vector
  sensor, or from accelerometer + gyroscope fusion in `core/xr_sensor.c`.
- **Marker-relative pose** — while a printed marker is visible, its
  position and orientation in camera space from a planar homography
  (`core/xr_marker.c`). The pose is only valid while the marker is in
  frame; it is not a world anchor.
- **Fixed-origin rendering** — virtual objects are placed relative to
  the camera's fixed origin. Turning your head rotates the view; walking
  around does not move the scene.

## What it does not provide

- **No 6-DOF positional tracking.** There is no reliable way to know
  where the device moved. Double-integrating accelerometer data drifts
  metres within seconds and is never done in this codebase.
- **No SLAM.** No feature tracking, no map, no relocalisation.
- **No spatial anchors.** Anchors require a SLAM backend (ARCore /
  OpenXR); the fallback has none.
- **No drift-free yaw.** Gyro-only yaw drifts (the sensor state tracks
  the accumulated drift estimate; see `xr_sensor.c`). The rotation-vector
  sensor is a fused estimate from the OS — its quality is the device's,
  not POORIA XR's.

## What upgrades tracking

| Backend | Tracking | Condition |
|---|---|---|
| `fallback-sensor` | 3-DOF orientation | always (sensors present) |
| `marker` | marker-relative pose while visible | camera + sensors |
| `arcore` | 6-DOF SLAM, certified devices only | `com.google.ar.core` installed **and** device certified; uncertified = orientation claim only, 6-DOF unverified |
| `openxr` | runtime-dependent: 6-DOF only with a positional reference space and position-valid poses, otherwise orientation only | OpenXR runtime present **and** `openxr_positional` probed from a real session (mock-validated only so far) |

`core/xr_capability.c` selects a backend only from what the host probe
actually reported. ARCore / ARKit bindings are stubs that fail loudly
(`init()` returns 0). The OpenXR backend (`core/xr_openxr.c`) is real
code behind the vtable, but it has been validated against a mock
loader only — never against a real runtime or HMD in this repository —
so OpenXR positional claims remain runtime-dependent and unverified
on hardware. See [OPENXR.md](OPENXR.md) and
[ARCORE_ARKIT.md](ARCORE_ARKIT.md).

## Visual-inertial tracking

A future milestone could add real 6-DOF via visual-inertial odometry
using established open-source libraries (e.g. ORB-SLAM3, VINS-Fusion,
Kalibr for calibration). That work is investigated in
[VISUAL_INERTIAL.md](VISUAL_INERTIAL.md) and is **not** part of the
shipped MVP. Until it lands and passes the acceptance tests there,
POORIA XR claims no SLAM anywhere.
