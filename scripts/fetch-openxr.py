#!/usr/bin/env python3
"""Refresh the vendored OpenXR headers in vendor/openxr/include.

The headers are committed (pinned below) so core builds need no
network. This script clones KhronosGroup/OpenXR-SDK at the pinned
commit and copies the three public headers plus the license files,
for when the pin is intentionally bumped. Mirrors the style of
scripts/fetch-pooria.py; unlike the POORIA fetch, nothing here is
added to .gitignore: the vendored copy is the build input.
"""

import os
import shutil
import subprocess
import sys
import tempfile

REPO = "https://github.com/KhronosGroup/OpenXR-SDK.git"
PINNED = "955db1688a7e783c24a3a6bf48f9ebef203715b9"
HEADERS = ["openxr.h", "openxr_platform.h", "openxr_platform_defines.h"]


def main() -> int:
    ref = os.environ.get("OPENXR_REF", PINNED)
    if len(sys.argv) > 1:
        ref = sys.argv[1]
    dest = os.path.join("vendor", "openxr", "include", "openxr")
    with tempfile.TemporaryDirectory() as tmp:
        clone = os.path.join(tmp, "OpenXR-SDK")
        subprocess.run(["git", "clone", "--depth", "1", REPO, clone], check=True)
        subprocess.run(["git", "-C", clone, "fetch", "--depth", "1", "origin", ref], check=True)
        subprocess.run(["git", "-C", clone, "checkout", ref], check=True)
        os.makedirs(dest, exist_ok=True)
        for name in HEADERS:
            shutil.copyfile(os.path.join(clone, "include", "openxr", name),
                            os.path.join(dest, name))
        for name in ("LICENSE", "COPYING.adoc"):
            src = os.path.join(clone, name)
            if os.path.exists(src):
                shutil.copyfile(src, os.path.join("vendor", "openxr", name))
    print(f"Vendored OpenXR headers @{ref} -> {dest}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
