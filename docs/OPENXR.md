# OpenXR backend

Status: **implemented, mock-validated, NOT device-validated**
(2026-12-31). `core/xr_openxr.c` is a real OpenXR backend behind the
`XrBackend` vtable. It has been built and exercised against a
deterministic **mock loader** in CI (`make test`: 132 + 7 checks).
It has **not** been run against any real OpenXR runtime, HMD, or
device in this repository, and no device/runtime compatibility is
claimed. Anything below that says "supported" means "implemented in
the code path", not "verified on hardware".

## How it works

- **Dynamic loading.** No OpenXR loader is linked. At init the
  backend `dlopen`s a loader (config path, else
  `POORIA_XR_OPENXR_LOADER`, else `libopenxr_loader.so.1` / `.so` /
  `.dylib`; an explicit path never falls back silently) and resolves
  entry points via `xrGetInstanceProcAddr`. POSIX/`dlopen` only —
  Windows hosts would need a direct-linked loader (not shipped).
- **Instance/session.** `xrCreateInstance` (requested extensions are
  filtered to what the runtime enumerates; `XR_MND_headless` is added
  for binding-less sessions when offered), `xrGetSystem` (HMD),
  `xrCreateSession`. The graphics binding is passed through as the
  session `next` chain: the host owns it (GL/Vulkan/EGL/Android
  specifics must not leak into core).
- **Reference space.** Enumerated per session; preference is the
  host's choice, then `LOCAL_FLOOR`, `LOCAL`, `STAGE`. No silent
  fallback to `VIEW`. Positional capability is claimed only when a
  positional space was chosen **and** a position-valid pose was
  observed (`xr_openxr_is_positional()`), which is the value a host
  should report as `XrDeviceProbe.openxr_positional`.
- **Views & swapchains.** The requested view configuration
  (default `PRIMARY_STEREO`) must be enumerated by the runtime or
  init fails. One color swapchain per view is created with the
  runtime's recommended rect/sample count and the enumerated format
  selected (host-preferred or first offered). Swapchain image slots
  use the OpenGL layout `{type,next,image}` by default; Vulkan/other
  hosts configure `swapchain_image_type` + `swapchain_image_stride`.
- **Frame lifecycle.** Two equivalent styles behind one state
  machine: the vtable (`update()` = wait+begin+locate+end with zero
  layers) for pose-only hosts, and the explicit
  `xr_openxr_begin_frame` / `xr_openxr_acquire_view_image` /
  `xr_openxr_release_view_image` / `xr_openxr_end_frame` path for
  rendering hosts. Mixing them is refused. `begin_frame` pumps
  `xrPollEvent` (READY → `xrBeginSession`, STOPPING/LOSS_PENDING →
  `xrEndSession`, EXITING → exit flag), then `xrWaitFrame` →
  `xrBeginFrame` → `xrLocateViews` when `shouldRender`. Each located
  view also gets a core off-axis projection (`XrMat4`) from its FOV.
  `end_frame` submits one projection layer from the located views
  and their acquired sub-images.
- **Poses.** OpenXR and core share conventions (right-handed, Y-up,
  -Z forward, xyzw quaternions), so conversion is 1:1 with
  normalisation. Orientation-only runtimes yield `pos = (0,0,0)` —
  position is never invented. `is_tracking` means an
  orientation-valid head pose is available.
- **Input.** Action sets/actions, suggested interaction-profile
  bindings, action sync, action spaces, and pose/float/boolean
  action states are forwarded (host supplies paths/profiles, e.g.
  via `xr_openxr_string_to_path`). Pose actions are located against
  a base space (`xr_openxr_reference_space()` accessor provided);
  inactive actions return inactive + identity, never fake data.
- **Probe.** `xr_openxr_runtime_probe()` actually loads the loader,
  creates an instance, and asks for the HMD system + stereo view
  config. It feeds `XrDeviceProbe.openxr_runtime`. It does not
  create a session, so it cannot claim positional tracking.
- **Shutdown.** Idempotent; ends the session if begun, destroys
  swapchains/space/session/instance, unloads the loader. A failed
  `init()` leaves the object clean enough to retry.
- **Threading.** Single-threaded, like the OpenXR session itself:
  drive everything from one thread.

## Validation status

| Claim | Evidence |
|---|---|
| Backend builds with vendored Khronos headers (OpenXR 1.1.67, SDK commit `955db16`) | `make core`, gcc `-std=c11 -Wall -Wextra -Wpedantic` |
| Full lifecycle init→frames→input→shutdown against a fake runtime | mock test: 132 checks |
| Session-state event script (READY/STOPPING/EXITING) | mock test `events` mode: 7 checks |
| Failure injection (instance/swapchain creation) cleans up and retries | mock test |
| Runs against a **real** OpenXR runtime | **not done** — no runtime/HMD in CI or the dev sandbox |
| Any specific device (Quest, desktop HMD, phone) | **not claimed** |

The deterministic fake loader is `core/tests/mock_openxr_loader.c`
(scripted via `MOCK_OPENXR_*` env vars, call-logged to
`MOCK_OPENXR_LOG`). It is a test double, clearly separated from the
real-device test below; passing mock tests says nothing about
hardware behaviour beyond the backend's own logic.

## Real-device validation (opt-in, manual)

`core/tests/test_xr_device_openxr.c` is compile-checked in CI but
**never run there**. To validate on a machine with a real runtime:

```sh
make -C core tests/test_xr_device_openxr
POORIA_XR_DEVICE_TEST=1 \
POORIA_XR_OPENXR_LOADER=/path/to/libopenxr_loader.so \
  ./core/tests/test_xr_device_openxr
# exit 77 = skipped (gate env not set); 1 = requested but failed
```

It probes the runtime, creates a **headless** session
(`XR_MND_headless`; no graphics binding), pumps frames until the
session begins, locates poses, syncs an empty action set, and
reports orientation/positional observations honestly. Headless
runtimes are uncommon (Monado supports `XR_MND_headless`); without
it, init fails until a host supplies a real graphics binding —
that failure is the correct, loud outcome.

## Supported / targeted runtimes

- **Validated on hardware: none.**
- **Targeted (by construction, unverified):** any OpenXR 1.0+
  runtime offering the requested view configuration and a
  LOCAL_FLOOR/LOCAL/STAGE reference space, with a loader loadable
  via `dlopen` on POSIX/Android/macOS hosts.
- **Not integrated:** the Android host (`android/`) does not
  instantiate this backend yet (it still uses sensors + marker +
  GLES directly, and never probes capability). Wiring it needs an
  EGL graphics binding and a bundled/session loader strategy on
  Android — future work, not claimed here.

## Limitations

- One session, one view configuration, color swapchains only (no
  depth swapchain, foveation, secondary views, or layers beyond a
  single projection layer).
- No spatial anchors / persistent spaces.
- `xr_openxr_update` (vtable) submits zero layers; rendering hosts
  must use the explicit frame API.
- Graphics rendering itself remains host code: the backend acquires
  swapchain images and hands back view poses/projections, but the
  host draws into the images (GL texture ids sit at the documented
  slot offset).
- The `openxr-stub` creator still exists as the explicit negative
  path (`init()` fails loudly); real hosts use
  `xr_openxr_create()`.
