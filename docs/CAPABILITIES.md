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
| `openxr_runtime` | `xr_openxr_runtime_probe()` — actually loads the loader, creates an instance, asks for the HMD system |
| `openxr_positional` | session probe: positional reference space chosen and position-valid poses observed (`xr_openxr_is_positional()`); never assumed from `openxr_runtime` alone |
| `has_gps` | `LocationManager` (scenes only; never tracking) |

## Selection order

1. **OpenXR** if a runtime was found (6-DOF claimed only when
   `openxr_positional` was also probed; otherwise orientation only).
2. **ARCore** if installed (6-DOF claimed only on certified devices;
   uncertified devices may still run ARCore in limited mode, but that
   is unverified and not claimed).
3. **Marker** if a camera plus any motion sensor exists.
4. **Fallback-sensor** if only motion sensors exist.
5. **None** — orientation-only UI with a clear message.

## What each backend may claim

| Backend | `can_do_6dof` | `can_do_positional` | Claim string |
|---|---|---|---|
| fallback-sensor | no | no | "3-DOF orientation only (no positional tracking, no SLAM)" |
| marker | no | no | "marker-relative pose while the marker is visible (not SLAM)" |
| arcore | certified only | certified only | "ARCore: 6-DOF SLAM on certified devices; limited mode is unverified otherwise" |
| openxr | only with positional probe | only with positional probe | "OpenXR: 6-DOF only with a positional reference space; otherwise orientation only (runtime-dependent)" |
| arkit | no (stub) | no (stub) | "ARKit: not implemented (no iOS host yet)" |

The claim strings are asserted by tests in both the C and POORIA suites
so they cannot silently drift. See [TRACKING.md](TRACKING.md).
