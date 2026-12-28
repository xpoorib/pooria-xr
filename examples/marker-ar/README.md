# Marker-based AR

Point the camera at the printed marker (`tools/make_marker.py --id 42`)
and a cube anchors to it. Tracking ends the moment the marker leaves
the frame — that is the honest limit of marker AR.

## Run (desktop simulation)

```sh
por run examples/marker-ar/main.pooria
```

## On Android

Choose **Marker AR** in the app. The host scans downscaled grayscale
frames with `core/xr_marker.c` (no ARCore, no root, no ADB), decodes
the 5x5 id + parity, and places the cube from a planar homography pose.

## Generate a marker

```sh
python3 tools/make_marker.py --id 42 --size 512 --out marker-42.png
```

Print at a known size (the scene declares `size_m: 0.1`); measuring
the printed marker is what makes distance estimates correct.
