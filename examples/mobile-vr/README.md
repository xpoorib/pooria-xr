# Mobile VR scene

Split-screen stereo VR on any phone: rotate the device to look around
a ring of six floating orbs. Head tracking is orientation-only —
walking around does not move the scene.

## Run (desktop simulation)

```sh
por run examples/mobile-vr/main.pooria
```

## On Android

Choose **Mobile VR** (landscape). The host renders the left eye into
the left half of the screen and the right eye into the right half
using `VR.stereo_frame` / `core/xr_vr.c`. IPD is 64 mm by default;
adjust it in the scene file if the scene looks too flat or too deep.

## Honesty note

No positional tracking, no room-scale, no guardian. This is a
cardboard-style orientation VR demo — do not walk around while using it.
