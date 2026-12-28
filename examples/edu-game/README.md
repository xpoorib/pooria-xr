# Camera-based educational game

"Find the marker": the game names a target marker id (7, 42, 3) and the
player holds that printed marker in front of the camera. Correct:
+10 points. Wrong marker: -3 (floor 0). No marker: keep looking.

## Run (desktop simulation)

```sh
por run examples/edu-game/main.pooria
```

The simulation scripts the frames, so the scoring rules are verified
without a camera. On Android the host feeds real decoded ids from
`core/xr_marker.c` into the same rules.
