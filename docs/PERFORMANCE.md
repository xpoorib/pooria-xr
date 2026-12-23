# Performance

## Budgets

| Path | Budget | How |
|---|---|---|
| Sensor fusion | < 0.5 ms/frame | Fixed-size math, no allocation (`xr_sensor_update`) |
| Marker scan | 160x120 grayscale | Downscaled Y-plane; BFS labelling with early bbox rejection |
| GL render | 60 FPS target | OpenGL ES 2.0, one program, prebuilt meshes, no per-frame allocation in `drawEntities` |
| Sync packet | 64 bytes fixed | Encode/decode without allocation (`xr_sync.c`) |

## Optimisations already in the code

- **Marker scan at 160x120.** Full-resolution scanning would cost
  ~20x the pixels; marker pose accuracy at this resolution is
  sufficient for the 5x5 grid.
- **Rotation-vector first.** When the fused sensor exists, no gyro
  integration or complementary filtering runs at all.
- **Accelerometer deadband.** Tilt correction is skipped when the
  sample is not near 1g, avoiding work that would corrupt the estimate.
- **Single GL program, prebuilt meshes.** Cube/sphere/plane/cylinder
  geometry is built once in `onSurfaceCreated`.
- **Stereo renders one shared scene** with only the view matrix
  changing between eyes.

## Profiling notes

- Measure with `adb shell dumpsys gfxinfo` on a physical device;
  emulators overstate CPU and understate GPU cost.
- Marker detection cost is dominated by BFS labelling. If a device
  struggles, reduce the scan size to 128x96 (the detector accepts
  any size >= 16x16) rather than lowering the frame rate of the GL
  renderer.
- The C core tests run under ASan/UBSan in CI (`make test-asan`) so
  performance work cannot trade correctness for speed.
