#!/usr/bin/env bash
# POORIA module + example tests. Requires a built `por` binary.
# Usage:  POR_BIN=/path/to/por bash tests/pooria/run_tests.sh
# Without POR_BIN, the pinned pooria-language is fetched and built
# into third_party/pooria-language/por (see scripts/fetch-pooria.py).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"

POR="${POR_BIN:-}"
if [ -z "$POR" ]; then
  if [ ! -x third_party/pooria-language/por ]; then
    python3 scripts/fetch-pooria.py
    make -s -C third_party/pooria-language
  fi
  POR="$ROOT/third_party/pooria-language/por"
fi
echo "Using por: $POR"
"$POR" version

fail=0
for f in modules/*.pooria; do
  echo "check $f"
  "$POR" check "$f" || fail=1
done

for t in tests/pooria/test_*.pooria examples/*/main.pooria; do
  echo "run $t"
  if ! out="$("$POR" run "$t" 2>&1)"; then
    echo "$out"
    fail=1
    continue
  fi
  echo "$out" | tail -n 3
  case "$t" in
    tests/pooria/test_*.pooria)
      if ! echo "$out" | grep -q '^ALL OK$'; then
        echo "MISSING 'ALL OK' in $t"
        fail=1
      fi
      ;;
  esac
done

if [ "$fail" -ne 0 ]; then
  echo "POORIA tests FAILED"
  exit 1
fi
echo "POORIA tests passed"
