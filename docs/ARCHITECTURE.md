# Architecture

```
┌────────────────────────── developer machine / CI ──────────────────────────┐
│  por (pooria-language @ pinned commit)                                     │
│    └─ compiles modules/*.pooria and examples/*/main.pooria (tested headlessly)   │
│  core/ (C11) ── math · sensors · rays · markers · capability · stereo ·    │
│    sync · scene · backend vtable · OpenXR backend (dlopen loader,           │
│    vendored Khronos headers; mock-validated, not device-validated)          │
└──────────────────────────────────────┬─────────────────────────────────────┘
                                       │  libpooriaxr.so (NDK/CMake)
┌──────────────────────────────────────▼─────────────────────────────────────┐
│  Android host (Java, framework-only, OpenGL ES 2.0, Camera2)               │
│    MainActivity ── mode picker · permission flow · privacy pause           │
│    XrRenderer   ── camera texture + primitives, mono & split-screen stereo │
│    SensorTracker── rotation vector / accel+gyro → JNI fusion              │
│    CameraController ── Camera2 preview + Y-plane tap for marker scanning │
│    SceneLoader  ── assets/scene-*.json (same format as examples/)         │
└─────────────────────────────────────────────────────────────────────────────┘
```

## Layers

1. **POORIA logic (`modules/*.pooria`)** — vectors/quaternions/poses
   (`XR`), orientation-only sensor helpers (`Sensor`), marker id decode
   and lock state machine (`Marker`), ray casting (`Ray`), stereo math
   (`VR`), sync packets (`Sync`), entity registry (`Scene`), backend
   selection (`Capability`). Pure POORIA over the stock `Math`/`JSON`/
   `Collections`/`Conversion` modules; tested with the real compiler.

2. **Portable core (`core/*.c`)** — the same math in C11, plus the
   pieces POORIA cannot do well: sensor fusion, homography pose, quad
   detection in grayscale frames, binary sync packets, and the backend
   vtable. No camera/GPU dependencies; the one OS touchpoint is the
   OpenXR backend's `dlopen` of a runtime loader (graphics binding is
   host-supplied). Unit-tested on the host, including against a
   deterministic mock OpenXR loader; real-device OpenXR validation is
   a separate opt-in test (see [OPENXR.md](OPENXR.md)).

3. **Android host (`android/`)** — owns the camera, sensors, and GL
   rendering. JNI exposes only two operations (fusion update, marker
   scan). It renders the scene JSON files that the POORIA examples use,
   so a scene designed in POORIA logic shows up on the device.

## Integration with the POORIA ecosystem

- **pooria-language** — compiler/VM at a pinned commit
  (`scripts/fetch-pooria.py`). XR never vendors it.
- **pooria-game** — the raylib/Box2D desktop framework shares the
  `native`-declaration pattern and module embedding approach. XR modules
  can be embedded into a game runtime the same way `pooria-game` embeds
  `modules/*.pooria`; doing so is documented, not yet shipped.
- **pooria-mobile** — Android APK builds use the same SDK/NDK pins
  (API 35, NDK 27.2.12479018). XR uses a native host rather than the
  per-event file protocol because XR needs a live camera/sensor loop.
  POORIA XR scenes are JSON, so a Mobile app can load and edit them.
- **pooria-vision** — does not exist (checked 2026-12-23; the GitHub
  repository returns 404). No integration is claimed. If it appears,
  its computer-vision pipeline should plug into `CameraController`'s
  frame tap.

## Data flow (marker mode)

```
Camera2 Y-plane ──downscale 160x120──▶ JNI nativeMarkerScan
                                              │ (core/xr_marker.c)
                                              ▼
                                    id + camera-space pose
                                              │
                              MainActivity ──▶ renderer (marker-anchored)
```

Orientation runs independently through `SensorTracker` → JNI fusion;
the renderer falls back to the orientation pose whenever no marker is
locked.
