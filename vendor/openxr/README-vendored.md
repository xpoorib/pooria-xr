# Vendored OpenXR headers

These are the public OpenXR headers from
[KhronosGroup/OpenXR-SDK](https://github.com/KhronosGroup/OpenXR-SDK)
at commit `955db1688a7e783c24a3a6bf48f9ebef203715b9` (OpenXR 1.1.67
headers), copied verbatim together with the SDK `LICENSE` /
`COPYING.adoc` (Apache-2.0).

They are build inputs only: `core/xr_openxr.c` includes
`<openxr/openxr.h>` to get types and `PFN_xr*` prototypes, loads a
real OpenXR loader dynamically at runtime, and never links a loader
library. Refresh with `python3 scripts/fetch-openxr.py [ref]`.

Vendoring the headers is not an OpenXR conformance claim and does
not imply compatibility with any runtime or device. See
`docs/OPENXR.md` for the actual validation status.
