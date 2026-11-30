#!/usr/bin/env bash
# mayhem/test.sh — run the search-provider self-test built by mayhem/build.sh (normal flags). It feeds
# known search terms and configuration files through src/searchprovider.cc's handle_terms /
# load_preferences_search and compares the exact result strings; each case prints PASS/FAIL.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

EXPECTED=15
bin="$SRC/mayhem/build/qsp_selftest"
if [ ! -x "$bin" ]; then
  echo "test.sh: $bin missing — run mayhem/build.sh first" >&2
  emit_ctrf qsp-selftest 0 "$EXPECTED"; exit 1
fi
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
out=$(TMPDIR="$tmp" "$bin" 2>&1); rc=$?
printf '%s\n' "$out"
passed=$(printf '%s\n' "$out" | grep -c '^PASS ' || true)
failed=$(printf '%s\n' "$out" | grep -c '^FAIL ' || true)
# Cases that never reported (crash, early exit, no-op binary) count as failures.
missing=$(( EXPECTED - passed - failed ))
[ "$missing" -gt 0 ] && failed=$(( failed + missing ))
[ "$rc" -ne 0 ] && [ "$failed" -eq 0 ] && failed=1
emit_ctrf qsp-selftest "$passed" "$failed"
