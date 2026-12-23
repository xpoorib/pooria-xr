#!/usr/bin/env python3
"""Fetch the pinned POORIA language sources into third_party/.

POORIA XR never vendors the compiler or VM: builds fetch
xpoorib/pooria-language at a pinned commit (override with POORIA_SRC
or --ref). Mirrors scripts/fetch-pooria.py in pooria-mobile.
"""

import os
import subprocess
import sys

REPO = "https://github.com/xpoorib/pooria-language.git"
PINNED = "b52ee819d0db11346a1edef8ec707cb721896152"


def main() -> int:
    ref = os.environ.get("POORIA_REF", PINNED)
    if len(sys.argv) > 1:
        ref = sys.argv[1]
    dest = os.path.join("third_party", "pooria-language")
    if os.environ.get("POORIA_SRC"):
        print(f"POORIA_SRC set: using {os.environ['POORIA_SRC']}")
        return 0
    if os.path.isdir(os.path.join(dest, ".git")):
        print(f"Already fetched at {dest} (ref {ref}); leaving as-is.")
        return 0
    os.makedirs("third_party", exist_ok=True)
    subprocess.run(["git", "clone", "--depth", "1", REPO, dest], check=True)
    subprocess.run(["git", "-C", dest, "fetch", "--depth", "1", "origin", ref], check=True)
    subprocess.run(["git", "-C", dest, "checkout", ref], check=True)
    print(f"Fetched pooria-language @{ref} -> {dest}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
