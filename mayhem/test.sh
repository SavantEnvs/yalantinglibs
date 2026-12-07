#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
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

# Run upstream's doctest suites that mayhem/build.sh built (normal flags) and sum doctest's
# "[doctest] test cases: N | P passed | F failed | S skipped" lines. A suite whose binary is
# missing, that prints no summary, or that exits non-zero counts as failed.
TB="$SRC/mayhem/build-tests"
passed=0; failed=0; skipped=0
# Cases skipped, by doctest filter, because their result depends on the host's network rather
# than on the code: coro_http_test cases that connect to external hosts (baidu.com, bing.com,
# httpbin.org, neverssl.com, unresolvable names), and the two coro_rpc_test cases that need a
# non-loopback interface ("testing client with local ip") or a route that drops packets to
# 10.255.255.1 (subcase "connect, ip timeout", matched as "connect? ip timeout" since doctest splits filters on commas).
HTTP_EXTERNAL='test bad address,test bad uri,test coro http bearer token auth request'
HTTP_EXTERNAL+=',test coro_http_client add header and url queries,test coro_http_client async_get'
HTTP_EXTERNAL+=',test coro_http_client async_http_connect,test coro_http_client connect/request timeout'
HTTP_EXTERNAL+=',test coro_http_client get,test coro_http_client not exist domain and bad uri'
HTTP_EXTERNAL+=',test coro_http_client request timeout,test coro_http_client using external io_context'
HTTP_EXTERNAL+=',test coro http proxy request,test coro http proxy request with port'
HTTP_EXTERNAL+=',test coro http redirect request,test inject failed,test multiple ranges download'
HTTP_EXTERNAL+=',test pass path not entire uri,test request https without init_ssl,test request with out buffer'
suite_args() {
  case "$1" in
    coro_http_test) printf '%s\n' "--test-case-exclude=$HTTP_EXTERNAL" ;;
    coro_rpc_test) printf '%s\n' "--test-case-exclude=testing client with local ip" \
                     "--subcase-exclude=connect? ip timeout" ;;
  esac
}
for suite in struct_pack_test test_json test_xml test_yaml test_struct_pb \
             coro_rpc_test coro_http_test reflection_test; do
  bin="$TB/$suite/$suite"
  mapfile -t args < <(suite_args "$suite")
  if [ ! -x "$bin" ]; then
    echo "test.sh: $bin missing (build.sh should have built it)" >&2
    failed=$((failed + 1)); continue
  fi
  log="$(cd "$TB/$suite" && "$bin" --no-colors "${args[@]}" 2>&1)"; rc=$?
  line="$(printf '%s\n' "$log" | grep -E '^\[doctest\] test cases:' | tail -1)"
  echo "$suite (exit $rc): ${line:-no doctest summary}"
  if [ -z "$line" ]; then failed=$((failed + 1)); continue; fi
  p=$(sed -E 's/.*\| *([0-9]+) passed.*/\1/' <<<"$line")
  f=$(sed -E 's/.*\| *([0-9]+) failed.*/\1/' <<<"$line")
  s=$(sed -E 's/.*\| *([0-9]+) skipped.*/\1/' <<<"$line")
  passed=$((passed + p)); failed=$((failed + f)); skipped=$((skipped + s))
  if [ "$rc" -ne 0 ] && [ "$f" -eq 0 ]; then failed=$((failed + 1)); fi
  if [ "$p" -eq 0 ]; then failed=$((failed + 1)); fi
done
emit_ctrf "doctest" "$passed" "$failed" "$skipped"
