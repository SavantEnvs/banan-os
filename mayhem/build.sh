#!/usr/bin/env bash
#
# mayhem/build.sh — build this repo's fuzz harness(es). EDIT per repo.
#
# Runs inside the commit image (mayhem/Dockerfile) as `mayhem` in /mayhem. The base image
# (ghcr.io/savantenvs/base) already exports the build contract — use these, don't redefine:
#   CC, CXX             stock clang / clang++
#   LIB_FUZZING_ENGINE  -fsanitize=fuzzer   (link into each harness that has a LLVMFuzzer entry)
#   SANITIZER_FLAGS     -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer
#                       (ASan + UBSan, both set to HALT — so Mayhem catches memory AND UB defects)
#   DEBUG_FLAGS         -g -gdwarf-3   (DWARF debug info — always on for fuzz/standalone builds,
#                       independent of the sanitizer off-switch; DWARF version must be < 4)
#   RUST_DEBUG_FLAGS    -C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3
#                       (thread through RUSTFLAGS on every cargo-fuzz build)
#   GO_DEBUG_FLAGS      -gcflags=all=-N -l
#                       (thread through go build / go-fuzz-build so the linked ELF keeps symbols)
#   SRC                 /mayhem (the repo source)
#
# Contract: build EVERYTHING here — one runnable binary per fuzz harness, AND the project's test
# suite (so mayhem/test.sh only has to RUN it, never compile). Keep it ADDITIVE (build upstream as
# upstream documents; don't edit upstream files). IMPORTANT: build the PROJECT ITSELF with
# $SANITIZER_FLAGS and $DEBUG_FLAGS (not just the harness) so the fuzzed code is instrumented
# AND carries DWARF < 4 symbols — otherwise ASan/UBSan only see the harness, not the library
# you're trying to find bugs in, and backtraces won't resolve project source lines. Build the TEST
# suite with the project's NORMAL flags (a clean, independent build) so test.sh stays an honest
# functional oracle and won't false-fail on benign UB. Leave the test binary/runner where test.sh
# expects it.
set -euo pipefail

# clang rejects SOURCE_DATE_EPOCH='' (empty) — it must be unset or a valid integer.
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

# Build knobs come from the ENVIRONMENT (overridable), with sane defaults — no if-statements,
# just parameter-expansion fallbacks. Default sanitizers are the base's ASan+UBSan (halting); override
# per build via the Dockerfile's `--build-arg SANITIZER_FLAGS="..."`.
# NB: SANITIZER_FLAGS uses `=` (no colon) on purpose — `=` only fills when the var is UNSET, so an
# explicit EMPTY value (`--build-arg SANITIZER_FLAGS=`) is honored and builds with NO sanitizers
# (useful when you want the program's natural crash / full backtrace, not an ASan report). The other
# knobs use `:=` (default on empty too). MAYHEM_JOBS sets build parallelism (falls back to nproc).
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
# DEBUG_FLAGS carries DWARF debug info INDEPENDENTLY of the sanitizer off-switch (so an empty
# SANITIZER_FLAGS still yields DWARF symbols). DWARF MUST be < 4 (Mayhem triage can't read >=4); clang-19's
# plain `-g` emits DWARF-5, so `-gdwarf-3` is explicit. Apply $DEBUG_FLAGS to the fuzz/harness/standalone
# builds (NOT the test/oracle build). Rust/Go carry the same intent via their language flags below.
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${RUST_DEBUG_FLAGS:=-C debuginfo=2 -C force-frame-pointers=yes -C llvm-args=-gdwarf-3}"
: "${GO_DEBUG_FLAGS:=-gcflags=all=-N -l}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
# SanCov for the library objects: $LIB_FUZZING_ENGINE only covers what is linked, so every fuzz/standalone compile
# and link also gets fuzzer-no-link (unconditionally, even with an empty SANITIZER_FLAGS).
: "${FUZZ_COV:=-fsanitize=fuzzer-no-link}"
# COVERAGE_FLAGS: empty by default → no effect on the normal oracle build. Set it via the Dockerfile's
# `--build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping"` to instrument the TEST
# build for source-coverage measurement (how much of the project the test suite actually exercises —
# a quality signal for the oracle; complements the anti-reward-hack sabotage check). APPEND it to the
# test build's compile+link flags in step 3 (NOT the fuzz build); after `test.sh` runs, merge with
# `llvm-profdata` and report with `llvm-cov`. Empty value is honored (`=`, not `:=`).
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS RUST_DEBUG_FLAGS GO_DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# banan-os is a freestanding hobby OS built with a cross toolchain; the userspace libraries we fuzz
# (BAN, LibImage, LibDEFLATE, LibFont, LibAudio) are plain C++20 that compile on the host as-is. We compile
# the real library sources directly (no cross toolchain). Debug printing (dprintln etc.) goes to a kernel/
# libc facility that does not exist on the host, so it is compiled out; stddbg maps to stderr.
L=userspace/libraries
INC=(-Imayhem/shim -IBAN/include -I$L/LibImage/include -I$L/LibDEFLATE/include -I$L/LibFont/include -I$L/LibAudio/include -I$L/LibQR/include)
DEFS=(-std=gnu++20 '-D__debug_print(...)=do{}while(0)' -Dstddbg=stderr -include stdio.h)
LIBSRC=(
  BAN/BAN/Assert.cpp BAN/BAN/StringView.cpp
  $L/LibImage/Image.cpp $L/LibImage/Netbpm.cpp $L/LibImage/PNG.cpp
  $L/LibDEFLATE/Decompressor.cpp $L/LibDEFLATE/HuffmanTree.cpp $L/LibDEFLATE/Compressor.cpp
  $L/LibFont/Font.cpp $L/LibFont/PSF.cpp
  $L/LibQR/QRCode.cpp $L/LibAudio/AudioStream.cpp $L/LibAudio/AudioStreams/WAVAudioStream.cpp
)
HARNESSES=(fuzz_png fuzz_netbpm fuzz_deflate fuzz_psf fuzz_wav fuzz_qr)
LIBC_HARNESSES=(fuzz_libc_string fuzz_libc_regex fuzz_libc_fnmatch)
# The userspace programs' parsers (http-server request parser, dhcp-client reply parser) are fuzzed by
# including the program's own .cpp into the harness (its main() renamed): no program source is copied or edited.
# They need a few POSIX headers that banan's headers pull in transitively (mayhem/shim/host_posix.h, net/if.h,
# stropts.h); the replies arrive over a real AF_UNIX datagram socketpair, so recvfrom is the program's own.
PROG_HARNESSES=(fuzz_http_request fuzz_dhcp_packet)
PROG_DEFS=(-include host_posix.h)

FUZZ_OBJ="$SRC/build/fuzz-obj"
TEST_OBJ="$SRC/build/test-obj"
mkdir -p "$FUZZ_OBJ" "$TEST_OBJ"

obj_name() { echo "$1" | tr '/' '_'; }

# 1) the project's own sources, sanitized, DWARF 3
# UBSan's "alignment" check is relaxed (only that check, only for these library objects): BAN::ByteSpan::as<T>()
# (BAN/include/BAN/ByteSpan.h) does reinterpret_cast<T&>(data + offset) on file data at arbitrary offsets, which
# is formally unaligned-access UB but benign on x86_64 (banan-os's only target) and halted every PNG/PSF input
# before the parser ran. Everything else in UBSan, and ASan, stays halting.
NO_ALIGN=
case "$SANITIZER_FLAGS" in *undefined*) NO_ALIGN=-fno-sanitize=alignment ;; esac
for f in "${LIBSRC[@]}"; do
  $CXX $SANITIZER_FLAGS $NO_ALIGN $FUZZ_COV $DEBUG_FLAGS -O1 "${DEFS[@]}" "${INC[@]}" -c "$f" -o "$FUZZ_OBJ/$(obj_name "$f").o" &
  while [ "$(jobs -rp | wc -l)" -ge "$MAYHEM_JOBS" ]; do wait -n; done
done
# banan-os LibC pieces (string.cpp, regex.cpp, fnmatch.cpp) with their symbols renamed banan_* so they sit next to
# the host libc. string.cpp's locale/errno-table functions need banan's own libc headers, so they are dropped
# from a generated copy (build/libc_string_host.cpp); the rest of the file is compiled unchanged.
LC=$L/LibC
awk -v drop="strcoll strcoll_l strxfrm strxfrm_l strsignal strerror strerror_r strerrorname_np strerrordesc_np" \
  -f mayhem/shim/drop_functions.awk "$LC/string.cpp" > "$SRC/build/libc_string_host.cpp"
libc_compile() { # <outdir> <flags...> -- <src> <names-header> <obj>
  local out="$1"; shift
  local flags=(); while [ "$1" != "--" ]; do flags+=("$1"); shift; done; shift
  $CXX "${flags[@]}" "${DEFS[@]}" "${INC[@]}" -include "$2" -c "$1" -o "$out/$3"
}
for kind in fuzz test; do
  if [ "$kind" = fuzz ]; then out="$FUZZ_OBJ"; flags=($SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS -O1); else out="$TEST_OBJ"; flags=(-O1 $COVERAGE_FLAGS); fi
  libc_compile "$out" "${flags[@]}" -- "$SRC/build/libc_string_host.cpp" mayhem/shim/libc_string_names.h libc_string.o &
  libc_compile "$out" "${flags[@]}" -- "$LC/regex.cpp" mayhem/shim/libc_regex_names.h libc_regex.o &
  libc_compile "$out" "${flags[@]}" -- "$LC/fnmatch.cpp" mayhem/shim/libc_fnmatch_names.h libc_fnmatch.o &
done
wait
$CXX $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$FUZZ_OBJ/lsan_off.o" &
$CC $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$FUZZ_OBJ/standalone_main.o" &
wait

# 2) each harness twice: libFuzzer binary and run-once standalone reproducer
for h in "${HARNESSES[@]}"; do
  $CXX $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS -O1 "${DEFS[@]}" "${INC[@]}" -c "mayhem/harnesses/$h.cpp" -o "$FUZZ_OBJ/$h.o"
  $CXX $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$FUZZ_OBJ/$h.o" "$FUZZ_OBJ"/{BAN_*,userspace_*,lsan_off}.o -o "/mayhem/$h"
  $CXX $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS "$FUZZ_OBJ/$h.o" "$FUZZ_OBJ/standalone_main.o" "$FUZZ_OBJ"/{BAN_*,userspace_*,lsan_off}.o -o "/mayhem/$h-standalone"
done

for h in "${LIBC_HARNESSES[@]}"; do
  case "$h" in
    fuzz_libc_string) objs=("$FUZZ_OBJ/libc_string.o") ;;
    fuzz_libc_regex) objs=("$FUZZ_OBJ/libc_regex.o") ;;
    fuzz_libc_fnmatch) objs=("$FUZZ_OBJ/libc_fnmatch.o") ;;
  esac
  $CXX $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS -O1 "${DEFS[@]}" "${INC[@]}" -c "mayhem/harnesses/$h.cpp" -o "$FUZZ_OBJ/$h.o"
  $CXX $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$FUZZ_OBJ/$h.o" "${objs[@]}" "$FUZZ_OBJ/lsan_off.o" -o "/mayhem/$h"
  $CXX $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS "$FUZZ_OBJ/$h.o" "$FUZZ_OBJ/standalone_main.o" "${objs[@]}" "$FUZZ_OBJ/lsan_off.o" -o "/mayhem/$h-standalone"
done

# The programs read network fields at unaligned offsets (reinterpret_cast<const uint32_t*>(options)): same benign
# x86_64 pattern as ByteSpan::as<T>(), so only the alignment check is relaxed here too.
for h in "${PROG_HARNESSES[@]}"; do
  $CXX $SANITIZER_FLAGS $NO_ALIGN $FUZZ_COV $DEBUG_FLAGS -O1 "${DEFS[@]}" "${PROG_DEFS[@]}" "${INC[@]}" -c "mayhem/harnesses/$h.cpp" -o "$FUZZ_OBJ/$h.o"
  $CXX $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$FUZZ_OBJ/$h.o" "$FUZZ_OBJ"/{BAN_*,lsan_off}.o -o "/mayhem/$h"
  $CXX $SANITIZER_FLAGS $FUZZ_COV $DEBUG_FLAGS "$FUZZ_OBJ/$h.o" "$FUZZ_OBJ/standalone_main.o" "$FUZZ_OBJ"/{BAN_*,lsan_off}.o -o "/mayhem/$h-standalone"
done

# 3) functional test binary with NORMAL flags (no sanitizers), run by mayhem/test.sh
for f in "${LIBSRC[@]}" mayhem/selftest.cpp mayhem/selftest_libc.cpp; do
  $CXX -O1 $COVERAGE_FLAGS "${DEFS[@]}" "${INC[@]}" -c "$f" -o "$TEST_OBJ/$(obj_name "$f").o" &
  while [ "$(jobs -rp | wc -l)" -ge "$MAYHEM_JOBS" ]; do wait -n; done
done
for f in mayhem/selftest_net.cpp mayhem/selftest_dhcp.cpp mayhem/selftest_dns.cpp; do
  $CXX -O1 $COVERAGE_FLAGS "${DEFS[@]}" "${PROG_DEFS[@]}" "${INC[@]}" -c "$f" -o "$TEST_OBJ/$(obj_name "$f").o" &
done
wait
$CXX $COVERAGE_FLAGS "$TEST_OBJ"/*.o -o "$SRC/build/selftest"
