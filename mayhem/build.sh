#!/usr/bin/env bash
# mayhem/build.sh — build the yalantinglibs fuzz harnesses and the upstream unit tests.
#
# yalantinglibs is header-only: "building the project" means compiling its headers into each
# harness, so every harness TU is compiled with $SANITIZER_FLAGS $DEBUG_FLAGS and the fuzzed code
# is instrumented. Outputs:
#   mayhem/out/fuzz_<name>              libFuzzer binaries (Mayhem targets)
#   mayhem/out/fuzz_<name>-standalone   run-once reproducers
#   mayhem/build-tests/<suite>/         upstream doctest suites, normal flags (run by test.sh)
# Both output dirs are gitignored (mayhem/.gitignore). No network access is needed.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
OUT="$SRC/mayhem/out"
mkdir -p "$OUT"

INCLUDES=(-I"$SRC/include" -I"$SRC/include/ylt" -I"$SRC/include/ylt/standalone"
          -I"$SRC/include/ylt/thirdparty")

# iguana's readers scan input 8 bytes at a time through unaligned uint64_t loads (SWAR), which
# x86 handles natively; UBSan's alignment check would fire on nearly every input, so only that
# check is relaxed. iguana's pb reader also memcpy()s zero bytes from a null data() of an empty
# vector (pb_reader.hpp), which trips nonnull-attribute on the first few inputs; that check is
# relaxed too. ASan and the rest of UBSan stay on and halting.
FUZZ_FLAGS=""
if [ -n "$SANITIZER_FLAGS" ]; then FUZZ_FLAGS="-fno-sanitize=alignment,nonnull-attribute"; fi
CXXSTD=(-std=c++20 -O1 -pthread)

HARNESSES=(fuzz_struct_pack fuzz_struct_json fuzz_json_value fuzz_struct_xml fuzz_struct_yaml
           fuzz_struct_pb fuzz_http_parser fuzz_websocket fuzz_http_server fuzz_rpc_server
           fuzz_http_client)

# 1) Shared objects: the LSan-off hook and the standalone driver (as C, so its
#    LLVMFuzzerTestOneInput reference is not mangled).
$CXX $SANITIZER_FLAGS $FUZZ_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$OUT/lsan_off.o"
$CC $SANITIZER_FLAGS $FUZZ_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"

# 2) Each harness: compile once (headers included), link twice.
build_harness() {
  local h="$1"
  $CXX "${CXXSTD[@]}" $SANITIZER_FLAGS $FUZZ_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link \
    "${INCLUDES[@]}" -I"$SRC/src/struct_pb/tests" \
    -c "$SRC/mayhem/harnesses/$h.cpp" -o "$OUT/$h.o"
  $CXX $SANITIZER_FLAGS $FUZZ_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE -pthread \
    "$OUT/$h.o" "$OUT/lsan_off.o" -o "$OUT/$h"
  $CXX $SANITIZER_FLAGS $FUZZ_FLAGS $DEBUG_FLAGS -pthread \
    "$OUT/$h.o" "$OUT/standalone_main.o" "$OUT/lsan_off.o" -o "$OUT/$h-standalone"
}
export -f build_harness
export OUT SRC FUZZ_FLAGS
export CXXSTD_S="${CXXSTD[*]}" INCLUDES_S="${INCLUDES[*]}"
# shellcheck disable=SC2016
printf '%s\n' "${HARNESSES[@]}" | xargs -P "$MAYHEM_JOBS" -I{} bash -c '
  CXXSTD=($CXXSTD_S); INCLUDES=($INCLUDES_S); build_harness "$1"' _ {}
for h in "${HARNESSES[@]}"; do test -x "$OUT/$h" && test -x "$OUT/$h-standalone"; done

# 3) Upstream unit tests (doctest), with normal flags — no sanitizers, no fuzz instrumentation.
TB="$SRC/mayhem/build-tests"
mkdir -p "$TB"
TEST_INC=(-I"$SRC/include" -I"$SRC/include/ylt" -I"$SRC/include/ylt/standalone"
          -I"$SRC/include/ylt/thirdparty" -I"$SRC/src/include")
build_suite() {  # build_suite <name> "<defines>" <sources...>
  local name="$1" defs="$2"; shift 2
  local dir="$TB/$name" objs=()
  mkdir -p "$dir"
  for s in "$@"; do objs+=("$dir/$(basename "$s" .cpp).o"); done
  printf '%s\n' "$@" | xargs -P "$MAYHEM_JOBS" -I{} bash -c \
    'src="$1"; o="$2/$(basename "$src" .cpp).o"; shift 2; exec "$@" -c "$src" -o "$o"' _ {} "$dir" \
    $CXX -std=c++20 -O1 -pthread $COVERAGE_FLAGS $defs "${TEST_INC[@]}"
  $CXX -pthread $COVERAGE_FLAGS "${objs[@]}" -o "$dir/$name"
}
build_suite struct_pack_test "-DSTRUCT_PACK_ENABLE_UNPORTABLE_TYPE -DTEST_IN_LITTLE_ENDIAN" \
  "$SRC"/src/struct_pack/tests/*.cpp
rm -rf "$TB/struct_pack_test/binary_data"
cp -r "$SRC/src/struct_pack/tests/binary_data" "$TB/struct_pack_test/binary_data"
build_suite test_json "" "$SRC"/src/struct_json/tests/{test_json,test_some,main}.cpp
build_suite test_xml "-DTHROW_UNKNOWN_KEY" "$SRC"/src/struct_xml/tests/{test_xml,test_xml_nothrow,main}.cpp
build_suite test_yaml "" "$SRC"/src/struct_yaml/tests/test_yaml.cpp
build_suite test_struct_pb "" "$SRC"/src/struct_pb/tests/main.cpp
# The coro_rpc / cinatra (coro_http) / reflection suites, each source list as in upstream's
# CMakeLists.txt with SSL, RDMA (ibverbs/GDR), NetworkDirect (Windows) and zlib off, which is
# upstream's own default configuration. (src/util/tests are plain static_assert/assert programs,
# not doctest suites; coro_io, metric and easylog are not built.) test.sh skips the cases that
# need the internet or a non-loopback interface.
build_suite coro_rpc_test "-DUNIT_TEST_INJECT -DSTRUCT_PACK_ENABLE_UNPORTABLE_TYPE -I$SRC/src/coro_rpc/tests" \
  "$SRC"/src/coro_rpc/tests/{test_acceptor,test_coro_rpc_server,test_coro_rpc_client,test_register_handler,test_router,test_connection,test_function_name,test_variadic,test_parallel,test_client_filter,test_abi_compatible,test_urma_rpc,rpc_api,main}.cpp
build_suite coro_http_test "-DINJECT_FOR_HTTP_CLIENT_TEST -DINJECT_FOR_HTTP_SEVER_TEST -I$SRC/src/coro_http/tests" \
  "$SRC"/src/coro_http/tests/{test_mixed,test_coro_http_server,test_cinatra,test_cinatra_websocket,test_http_parse,test_http_client_filter,test_http_ssl_mutual_auth,main}.cpp
build_suite reflection_test "" "$SRC"/src/reflection/tests/test_reflection.cpp
