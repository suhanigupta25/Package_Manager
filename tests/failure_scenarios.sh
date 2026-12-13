#!/bin/bash
# Runs safepkg against a local fake registry and checks that failed installs
# leave nothing behind.   Usage: bash tests/failure_scenarios.sh build/safepkg
BIN=$(realpath "$1")
REG="$(cd "$(dirname "$0")" && pwd)/fake_registry.py"
PORT=19100

run() {  # name  bad-package  mode
  local port=$((PORT++))
  local dir=$(mktemp -d)
  cd "$dir"
  python3 -I "$REG" $port $2 $3 & local server=$!
  sleep 0.7
  export SAFEPKG_REGISTRY_URL=http://127.0.0.1:$port
  "$BIN" init >/dev/null
  echo "=== $1"
  "$BIN" install app 2>&1 | grep -E "Installation failed|completed" | head -2
  echo "node_modules: [$(ls node_modules 2>/dev/null | tr '\n' ' ')]  lockfile: $([ -f safepkg-lock.json ] && echo yes || echo no)  manifest has app: $(grep -c '"app"' safepkg.json)"
  kill $server 2>/dev/null; wait $server 2>/dev/null
  cd - >/dev/null; rm -rf "$dir"
}

run "normal install (expect all 3 packages, lockfile yes)" "" ""
run "download fails (expect nothing installed)"            lib http500
run "archive cut in half (expect integrity failure)"        lib truncate
run "wrong version inside the archive (expect nothing)"    lib wrongver
run "registry checksum does not match (expect nothing)"      lib badhash
run "file swapped after checksum was made (expect nothing)"  lib swapped
run "no checksum published (warning, installs normally)"     lib noint