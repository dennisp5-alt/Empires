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
"${CXX:-g++}" -std=c++20 -O2 -Wall -Wextra \
  -I "$work/upstream/src" -I "$work/upstream/third_party" \
  "$work/upstream/src/core/Rules.cpp" "$here/rules_probe.cpp" -o "$work/rules_probe"
"$work/rules_probe" "$here/rules.json"
