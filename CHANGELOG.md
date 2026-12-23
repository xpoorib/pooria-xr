# Changelog

## 0.1.0 — 2026-12-23 (MVP)

ARCore-independent extended reality framework for POORIA:

- Portable C11 core: math, orientation-only sensor fusion, raycasting,
  printed-marker detection + homography pose, capability detection,
  stereo VR math, sync packets, scene registry, backend vtable.
- POORIA modules: `XR`, `Sensor`, `Marker`, `Ray`, `VR`, `Sync`,
  `Scene`, `Capability` — all `por check`-clean and tested with the
  real compiler.
- Android host (Java, OpenGL ES 2.0, Camera2): Viewer, Marker AR,
  Mobile VR, Edu Game, Interactive 3D modes. Framework-only, no
  AndroidX. Debug APK built and verified in CI.
- Five examples, each runnable headless.
- Marker generator (`tools/make_marker.py`).
- Documentation: tracking honesty contract, architecture, privacy,
  performance, multiplayer, OpenXR/ARCore/ARKit plans, and the
  visual-inertial milestone investigation.

Not included: ARCore/OpenXR/ARKit bindings (stubs), visual-inertial
SLAM, spatial anchors, multiplayer server, iOS.
