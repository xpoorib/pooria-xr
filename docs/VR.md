# Mobile VR

Split-screen stereo on any phone. The head pose comes from
orientation sensors only — there is no positional tracking, no
room-scale, and no guardian. Do not walk around while using it.

## How it works

- `VR.stereo_frame` (`modules/VR.pooria`) / `xr_stereo_frame`
  (`core/xr_vr.c`) shift the head pose by ±IPD/2 (default 64 mm)
  along the head's right vector and split the screen into two
  viewports: left/right halves in landscape, top/bottom in portrait.
- Symmetric frustums (fov 60° vertical, near 0.05 m, far 100 m).
  Eyes offset in world space gives correct binocular disparity for
  far scenes; this is the standard cardboard-style model.

## Refining to off-axis frustums

True off-axis rendering shifts each eye's near-plane window by the
eye offset so both eyes converge on the same near-plane point. The
`xr_mat4_off_axis` helper in `core/xr_math.c` implements the
projection; wiring it into the renderer (with a per-eye aspect
derived from the viewport) is a documented follow-up. The current
symmetric model is correct enough for the MVP and is what the tests
pin down.

## Comfort

- Default IPD 64 mm; adjust in `scene-mobile-vr.json` if the scene
  looks too flat or too deep.
- No artificial locomotion: turning your head is the only input.
