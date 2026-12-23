# OpenXR integration (planned)

Status: **interface only**. `core/xr_backend.h` defines the backend
vtable and `xr_backend_openxr_stub_create()` returns a stub whose
`init()` fails loudly. No OpenXR SDK is linked in the MVP, and no
6-DOF claim is made on any device.

## Design (when the SDK is linked)

1. **Runtime discovery** — probe for an OpenXR runtime via the loader
   (`xrGetInstanceProcAddr` / `xrCreateInstance` with
   `XR_KHR_OPENXR_...` extension checks). The result feeds
   `XrDeviceProbe.openxr_runtime`.
2. **Session** — `xrCreateSession` with the system display space;
   `xrBeginSession` on the GL thread. Feature set: at minimum
   `XR_EXT_local_...` analogues — local floor if the runtime exposes it,
   otherwise local space (which still has no positional tracking on
   many mobile runtimes — the claim follows the runtime's actual
   `XR_REFERENCE_SPACE_TYPE` support).
3. **Pose source** — `xrLocateViews` for head pose; `xrLocateSpace`
   for anchored spaces. The vtable's `update()` wraps these and
   converts to `XrPose` (right-handed, Y-up, -Z forward).
4. **Rendering** — swapchain per view; the existing `XrRenderer`
   geometry draws into each swapchain image with the view's
   `fov`/`pose`. Depth pre-pass matches the current pipeline.
5. **Anchors** — only when `XR_EXT_spatial_anchors` (or the runtime's
   equivalent) is present; otherwise anchors report "unsupported",
   never fake persistence.

## Acceptance criteria for landing

- Head pose from a real OpenXR runtime on at least one device class.
- `xr_backend_openxr_stub_create()` replaced by a real backend behind
  the same vtable; capability tests updated.
- A CI job that builds with the OpenXR SDK (vendored headers, no
  network at build time) and runs the backend smoke test.
- Documentation updated so the OpenXR row in [TRACKING.md](TRACKING.md)
  matches demonstrated behaviour.

Until then, OpenXR is a design note, not a feature.
