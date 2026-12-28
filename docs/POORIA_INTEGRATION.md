# POORIA integration

## pooria-language (compiler + VM)

XR fetches the pinned compiler via `scripts/fetch-pooria.py`
(commit `b52ee819d0db11346a1edef8ec707cb721896152`, override with
`POORIA_SRC` / `POORIA_REF`). `modules/*.pooria` use only stock
modules (`Math`, `JSON`, `Collections`, `Conversion`) plus relative
`use` imports, so they compile with the unmodified `por` binary —
verified by `tests/pooria/run_tests.sh` on every CI run.

POORIA type rules that shape the modules: type annotations are
unqualified (imported types like `Vec3` come in via `use "XR".`),
`Collections.push` is `List[Any]`-only, and there are no shift
operators. The modules are written around all three.

## pooria-game

`pooria-game` embeds `.pooria` modules next to the standard library
with upstream's `tools/embed.py`, using `native` declarations for
host functions. XR modules can be embedded the same way into a game
runtime; the shared pattern is deliberate. The Android host uses
its own GL renderer instead of raylib because XR needs a camera
texture and split-screen stereo, which raylib's desktop-oriented
pipeline does not provide. Embedding XR modules into a
`pooria-game` binary is documented here but not yet shipped.

## pooria-mobile

pooria-mobile builds Android APKs from `.pbc` + a Kotlin host using
the same SDK/NDK pins (API 35, NDK 27.2.12479018). XR uses a
native Java host instead of the per-event file protocol because XR
needs a live camera/sensor loop, not request/response turns. Scene
JSON is the shared format: a Mobile app can load and edit
`scene-*.json` files and the XR host renders them unchanged.

## pooria-vision

Does not exist (checked 2026-12-23; GitHub returns 404). No
integration is claimed. If it appears, its frame pipeline should plug
into `CameraController`'s Y-plane tap.
