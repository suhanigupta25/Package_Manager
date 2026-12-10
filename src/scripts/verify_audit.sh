#!/usr/bin/env bash
# Usage: ./scripts/verify_audit.sh /full/path/to/safepkg
SAFEPKG="${1:?usage: verify_audit.sh /full/path/to/safepkg}"
WORK="$(mktemp -d)"
cd "$WORK" || exit 1
echo "Working in $WORK"

echo; echo "=== Test A: empty project (expect: No packages installed, exit 0)"
"$SAFEPKG" init
"$SAFEPKG" audit
echo "exit code: $?"

echo; echo "=== Test B: known-vulnerable package (expect: advisories listed, exit 1)"
"$SAFEPKG" install lodash@4.17.15
"$SAFEPKG" audit
code=$?
echo "exit code: $code"

echo; echo "=== Test C: OSV unreachable (expect: 'Audit failed: ...', exit 2)"
SAFEPKG_OSV_URL=http://127.0.0.1:1 "$SAFEPKG" audit
echo "exit code: $?"