# Runtime capability detection

At startup the Android host probes real device APIs and passes the
result to `xr_capability_select` (`core/xr_capability.c`) /
`Capability.select` (`modules/Capability.pooria`). The selection is made
only from reported facts:

| Probe | Source |
|---|---|
| `has_camera` | `CameraManager.getCameraIdList()` |
| `has_accelerometer` / `has_gyroscope` / `has_rotation_vector` | `SensorManager` |
| `arcore_installed` | `PackageManager` lookup of `com.google.ar.core` |
| `openxr_runtime` | OpenXR loader probe (stub until a runtime SDK is linked) |
| `has_gps` | `LocationManager` (scenes only; never tracking) |

## Selection order

1. **OpenXR** if a runtime was found.
2. **ARCore** if installed (certified flag only changes the reason
   string — uncertified devices may still run ARCore in limited mode).
3. **Marker** if a camera plus any motion sensor exists.
4. **Fallback-sensor** if only motion sensors exist.
5. **None** — orientation-only UI with a clear message.

## What each backend may claim

| Backend | `can_do_6dof` | `can_do_positional` | Claim string |
|---|---|---|---|
| fallback-sensor | no | no | "3-DOF orientation only (no positional tracking, no SLAM)" |
| marker | no | no | "marker-relative pose while the marker is visible (not SLAM)" |
| arcore | yes | yes | "6-DOF positional + orientation (ARCore SLAM)" |
| openxr | yes | yes | "6-DOF positional + orientation (OpenXR runtime)" |

The claim strings are asserted by tests in both the C and POORIA suites
so they cannot silently drift. See [TRACKING.md](TRACKING.md).
