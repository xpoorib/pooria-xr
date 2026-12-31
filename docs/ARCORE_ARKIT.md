# ARCore and ARKit (optional backends)

Status: **optional, not yet linked**. Both are behind the
`XrBackend` vtable and are selected only when capability detection
reports them. The shipped stubs fail loudly at `init()`.

## ARCore (Android)

- Detection: `PackageManager` lookup for `com.google.ar.core` plus a
  Play Services for AR availability check. Certification status gates
  the 6-DOF claim (`xr_capability_select`): certified devices may
  claim 6-DOF; uncertified devices are selected but reported as
  orientation-only until tracking is verified — uncertified devices
  may run ARCore in limited mode, but that is unverified here.
- Intended integration: `ArSession` + `ArSceneView` (or a raw
  `ArSession` feeding the existing renderer through the JNI vtable).
  Session configuration: `PlaneFindingMode.HORIZONTAL_PLANES` +
  `DepthMode` off by default (depth is opt-in and expensive).
- Anchors: `Anchor` objects from detected planes / hit results,
  mapped to `XrPose` updates. Anchor persistence across sessions uses
  ARCore's cloud/local anchor storage only when the user opts in.

## ARKit (iOS)

- iOS is a future milestone (pooria-mobile is Android-only today).
  The intended design mirrors Android: Swift host shell, same `.pbc`
  and scene JSON, `ARSession` with `ARWorldTrackingConfiguration`.
- Until an iOS host exists, ARKit support is a design note. No iOS
  claim is made anywhere in this repository.

## Fallback guarantee

If ARCore/ARKit initialisation fails at runtime (e.g. services were
uninstalled), the host falls back to the marker + orientation backend
and tells the user. It never blocks on an unavailable backend.
