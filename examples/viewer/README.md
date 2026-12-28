# Virtual object viewer

A fallback-sensor viewer: primitives are placed in front of the camera
and move with device orientation. No ARCore, no positional tracking —
the scene is anchored to a fixed origin and only rotates with the head.

## Run (desktop simulation)

```sh
por run examples/viewer/main.pooria
```

## On Android

Open the POORIA XR app and choose **Viewer**. The host renders
`scene.json` with OpenGL ES 2.0 over the live camera feed. Tap to cycle
the selected object; tilting the device rotates the scene.

## Honesty note

This is 3-DOF orientation only. The objects do not stay fixed in the
world when you move — only when you turn.
