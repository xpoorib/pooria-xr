# Interactive 3D AR demo

Tap an object to select it, drag to move it, pinch to scale it. The
tap ray comes from the head pose through the tap point (screen-space
interaction); the hit test is `Scene.raycast` / `core/xr_scene.c`.

## Run (desktop simulation)

```sh
por run examples/interactive-3d/main.pooria
```

## On Android

Choose **Interactive 3D**. Gestures are handled by the host and applied
through the same scene operations the simulation exercises.
