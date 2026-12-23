# Visual-inertial tracking — advanced milestone (investigation)

Status: **not implemented**. This document records the research and
the acceptance gate so the milestone can start without re-litigating
choices. The shipped MVP deliberately has no SLAM.

## Why visual-inertial

Marker + orientation AR fails when the marker leaves the frame and
cannot anchor objects in the world. Visual-inertial odometry (VIO)
fuses camera frames with IMU data to estimate 6-DOF motion — the
only honest path to positional tracking on uncertified devices.

## Candidate libraries (established, open source)

| Library | Type | Notes |
|---|---|---|
| ORB-SLAM3 | Visual-inertial SLAM (monocular + IMU) | Mature, GPU/CPU variants; heavyweight; needs careful integration |
| VINS-Fusion | Visual-inertial odometry | Lighter than full SLAM; good drift behaviour; ROS-oriented upstream |
| Kalibr | Camera + IMU calibration | Needed regardless: VIO quality is calibration-bound |
| OpenVINS | Visual-inertial estimator | Modern, well-structured; good candidate for a from-scratch integration |

Android-specific constraints: single camera (no stereo baseline),
no hardware timestamp synchronisation guarantee between camera and
IMU, and thermal throttling on sustained load. Any integration must
measure, not assume, frame/IMU synchronisation quality.

## Proposed architecture

```
Camera2 frames ──┐
                 ├─▶ VIO estimator (native, off the GL thread)
IMU (accel+gyro) ┘        │
                          ▼
                    pose graph / keyframes
                          │
                    XrBackend vtable (new backend kind)
```

The estimator runs as a native library loaded behind the same
`XrBackend` vtable, so capability detection can select it only when
calibration data exists and the estimator reports lock. Marker and
orientation backends remain the fallback.

## Acceptance gate (all must pass before any claim)

1. **Calibration**: Kalibr-produced camera/IMU calibration files
   shipped as test fixtures; the app refuses VIO without them.
2. **Accuracy**: on a public dataset (e.g. EuRoC) the estimator's
   absolute trajectory error is measured and published in this doc.
3. **Android demo**: a device build that shows VIO pose, with
   marker/orientation fallback when VIO loses track.
4. **Performance**: sustained 30 FPS pose updates on a mid-range
   device without thermal shutdown in a 10-minute soak test.
5. **Honest degradation**: when VIO is not locked, the UI says
   "orientation only" — never interpolates a fake anchor.

## Milestone order

1. Calibration tooling + dataset harness (host-side, CI-testable).
2. Estimator spike (OpenVINS or VINS-Fusion) on EuRoC.
3. Android integration behind the backend vtable.
4. Only then: update [TRACKING.md](TRACKING.md) and the capability
   table.
