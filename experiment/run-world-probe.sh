#!/usr/bin/env bash
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
pin=95cb8a059d960549a61e1e6eb0a0e0c96ebb9f6a
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
git init -q "$work/upstream"
git -C "$work/upstream" remote add origin https://github.com/Zaydme/openaok.git
git -C "$work/upstream" fetch --depth=1 origin "$pin"
git -C "$work/upstream" checkout -q --detach FETCH_HEAD
test "$(git -C "$work/upstream" rev-parse HEAD)" = "$pin"
python3 "$here/prepare-world.py" "$work/pack"
# Only the disposable checkout's entry point and compile configuration change.
# This invokes the real simulation rather than a mock or rewritten mini-engine.
cp "$here/world_probe.cpp" "$work/upstream/src/main.cpp"
cp "$here/original_ai.h" "$work/upstream/src/original_ai.h"
cp "$here/original_view.h" "$work/upstream/src/original_view.h"
python3 - "$work/upstream/CMakeLists.txt" <<'PY'
import pathlib,sys
p=pathlib.Path(sys.argv[1])
s=p.read_text()
s=s.replace("set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)", "set(CMAKE_INTERPROCEDURAL_OPTIMIZATION FALSE)")
s=s.replace("-Wpedantic -Werror -O3", "-Wpedantic -O1")
s=s.replace('file(GLOB_RECURSE HEADERS', 'list(FILTER SOURCES EXCLUDE REGEX "/src/verify/")\nfile(GLOB_RECURSE HEADERS')
p.write_text(s)
PY
cmake -S "$work/upstream" -B "$work/build" -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build "$work/build" --parallel "${BUILD_JOBS:-2}"
# Run all gates independently, preserving diagnostic output if one fails.
failed=0
for stage in 1 2 3; do
  echo "=== Native simulation gate $stage ==="
  (cd "$work/build" && ./OpenAoK "$work/pack" "$stage") || failed=1
done
echo "=== Stage 3 autonomous AI tournament ==="
if [ "$failed" -eq 0 ]; then
  (cd "$work/build" && ./OpenAoK "$work/pack" 4 "${AI_MATCHES:-100}") || failed=1
  echo "=== Stage 3B coordinated extended AI tournament ==="
  (cd "$work/build" && ./OpenAoK "$work/pack" 5 "${AI_MATCHES:-100}") || failed=1
else
  echo "AI tournament skipped: foundational regression failed"
fi
echo "=== Stage 3C paired policy comparison and obstacle maps ==="
(cd "$work/build" && ./OpenAoK "$work/pack" 6 "${AI_PAIR_SEEDS:-50}") || failed=1
(cd "$work/build" && ./OpenAoK "$work/pack" 7 "${AI_MATCHES:-100}") || failed=1
echo "=== Stage 4A native SDL graphics and input ==="
mkdir -p "$here/../artifacts"
(cd "$work/build" && ./OpenAoK "$work/pack" 8 "$here/../artifacts/empires-preview.bmp") || failed=1
exit "$failed"
