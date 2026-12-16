#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "Usage: $0 /path/to/safepkg" >&2
    exit 2
fi

BIN="$(realpath "$1")"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REGISTRY="$SCRIPT_DIR/fake_registry.py"
PORT="${SAFEPKG_TEST_PORT:-19237}"
WORK="$(mktemp -d)"
SERVER=""

cleanup() {
    if [[ -n "$SERVER" ]]; then
        kill "$SERVER" 2>/dev/null || true
        wait "$SERVER" 2>/dev/null || true
    fi
    rm -rf "$WORK"
}
trap cleanup EXIT

python3 -I "$REGISTRY" "$PORT" &
SERVER=$!

# Wait until the local fake registry is ready.
python3 - "$PORT" <<'PY'
import sys
import time
import urllib.request

url = "http://127.0.0.1:{}/app".format(sys.argv[1])
for _ in range(50):
    try:
        urllib.request.urlopen(url, timeout=0.2).read()
        break
    except Exception:
        time.sleep(0.1)
else:
    raise SystemExit("fake registry did not start")
PY

cd "$WORK"
export SAFEPKG_REGISTRY_URL="http://127.0.0.1:$PORT"

pass_test() { echo "PASS $1"; }
fail_test() { echo "FAIL $1" >&2; exit 1; }

# Create a genuine lockfile using SafePkg's regular install path.
"$BIN" init >/dev/null
"$BIN" install app >/dev/null || fail_test "initial install to create lockfile"
[[ -f safepkg-lock.json ]] || fail_test "initial install did not create lockfile"
cp safepkg.json manifest.expected
cp safepkg-lock.json lockfile.expected
rm -rf node_modules

# Force the locked-install path to download and verify every package.
"$BIN" install >locked-install.log 2>&1 || {
    cat locked-install.log
    fail_test "valid locked install"
}
for package in app lib core; do
    [[ -f "node_modules/$package/package.json" ]] ||
        fail_test "locked install did not install $package"
done
pass_test "valid lockfile installs all locked packages"

# Packages are staged alphabetically. Corrupting lib's checksum means app
# and core are staged first, then the transaction must roll them back.
rm -rf node_modules
python3 - <<'PY'
import json
from pathlib import Path

path = Path("safepkg-lock.json")
data = json.loads(path.read_text())
data["packages"]["lib"]["integrity"] = "sha512-AAAA"
path.write_text(json.dumps(data, indent=2) + "\n")
PY
cp safepkg-lock.json tampered-lockfile.expected

if "$BIN" install >tampered-install.log 2>&1; then
    cat tampered-install.log
    fail_test "tampered lockfile checksum was accepted"
fi

grep -qi "integrity" tampered-install.log || {
    cat tampered-install.log
    fail_test "failure did not report integrity validation"
}

[[ ! -e node_modules ]] ||
    fail_test "failed locked install left node_modules behind"
cmp -s safepkg.json manifest.expected ||
    fail_test "failed locked install changed the manifest"
cmp -s safepkg-lock.json tampered-lockfile.expected ||
    fail_test "failed locked install changed the lockfile"

pass_test "tampered checksum is rejected and staged packages are rolled back"
pass_test "failed locked install preserves manifest and lockfile"

echo "All locked-install integration scenarios passed."
