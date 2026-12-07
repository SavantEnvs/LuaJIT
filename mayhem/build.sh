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
# COVERAGE_FLAGS: empty by default → no effect on the normal oracle build. Set it via the Dockerfile's
# `--build-arg COVERAGE_FLAGS="-fprofile-instr-generate -fcoverage-mapping"` to instrument the TEST
# build for source-coverage measurement (how much of the project the test suite actually exercises —
# a quality signal for the oracle; complements the anti-reward-hack sabotage check). APPEND it to the
# test build's compile+link flags in step 3 (NOT the fuzz build); after `test.sh` runs, merge with
# `llvm-profdata` and report with `llvm-cov`. Empty value is honored (`=`, not `:=`).
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS RUST_DEBUG_FLAGS GO_DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# LuaJIT builds in place under src/ (plain GNU make; host tools minilua/buildvm generate lj_vm.S,
# lj_*def.h and luajit.h). We build three independent copies out of tree, under the gitignored
# mayhem/build-*/ (mayhem/.gitignore): cp -a keeps source mtimes, so a re-run only recompiles what
# changed (idempotent), and an edited source is newer than its object.
#   build-fuzz : libluajit.a with $SANITIZER_FLAGS + SanCov (-fsanitize=fuzzer-no-link) → fuzzers
#   build-repro: libluajit.a with $SANITIZER_FLAGS, no SanCov → *-standalone reproducers (links
#                cleanly even with an empty SANITIZER_FLAGS, where no runtime provides SanCov hooks)
#   build-test : the stock luajit executable with upstream's NORMAL flags → mayhem/test.sh
# Only TARGET_* flags carry sanitizers, so the host build tools stay uninstrumented.
# XCFLAGS: LUAJIT_USE_SYSMALLOC (system malloc, so ASan sees allocations), LUA_USE_ASSERT +
# LUA_USE_APICHECK (internal assertions abort → bug oracle). NOT LUAJIT_ENABLE_CHECKHOOK: with it,
# every trace starts with a `hookmask == 0` guard, and since fuzz_exec_interp/fuzz_strlib keep a count
# hook set, compiled trace bodies would never run; fuzz_exec_jit sets no hook (fuzz_exec.c).
# UBSan checks relaxed on the LIBRARY compile only (harnesses keep the full set; ASan stays fully
# on): LuaJIT relies on these idioms everywhere and each one halts on the first seed:
#   function           lj_gc.c frees every object type through one generic free-function pointer
#   shift-base         signed left shifts in lj_buf/lj_str/lj_strscan hashing and packing
#   pointer-overflow   null + 0 in lj_parse/lj_buf (empty buffers)
#   alignment          member access on sentinel/odd GCobj addresses (lj_parse var info)
#   float-cast-overflow lj_num2int relies on x86 cvttsd2si for out-of-range doubles (lj_lib.c)
#   null               member access on obj2gco(NULL) to store a NULL metatable (lj_serialize.c);
#                      a real NULL dereference still faults and ASan reports the SEGV
#   nonnull-attribute  memcpy(NULL, src, 0) on empty buffers (lj_buf.h)
UBSAN_RELAX="-fno-sanitize=function,shift-base,pointer-overflow,alignment,float-cast-overflow,null,nonnull-attribute"
XC="-DLUAJIT_USE_SYSMALLOC -DLUA_USE_ASSERT -DLUA_USE_APICHECK"

stage() {  # stage <dir>: copy the upstream tree pieces the Makefile needs
  mkdir -p "$1"
  cp -a "$SRC/src" "$SRC/dynasm" "$SRC/.relver" "$1/"
}

stage mayhem/build-fuzz
env -u CFLAGS -u LDFLAGS make -C mayhem/build-fuzz/src -j"$MAYHEM_JOBS" libluajit.a \
  CC="$CC" CCDEBUG="$DEBUG_FLAGS" XCFLAGS="$XC" \
  TARGET_CFLAGS="$SANITIZER_FLAGS $UBSAN_RELAX $DEBUG_FLAGS -fsanitize=fuzzer-no-link"

stage mayhem/build-repro
env -u CFLAGS -u LDFLAGS make -C mayhem/build-repro/src -j"$MAYHEM_JOBS" libluajit.a \
  CC="$CC" CCDEBUG="$DEBUG_FLAGS" XCFLAGS="$XC" TARGET_CFLAGS="$SANITIZER_FLAGS $UBSAN_RELAX $DEBUG_FLAGS"

stage mayhem/build-test
env -u CFLAGS -u LDFLAGS make -C mayhem/build-test/src -j"$MAYHEM_JOBS" luajit \
  CC="$CC" TARGET_CFLAGS="$COVERAGE_FLAGS" TARGET_LDFLAGS="$COVERAGE_FLAGS"

$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o mayhem/build-fuzz/lsan_off.o
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o mayhem/build-repro/standalone_main.o

harness() {  # harness <name> <source> [extra cflags...]
  local name="$1" srcf="mayhem/harnesses/$2"; shift 2
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$@" -Imayhem/build-fuzz/src "$srcf" \
    mayhem/build-fuzz/lsan_off.o mayhem/build-fuzz/src/libluajit.a -lm -ldl -o "/mayhem/$name"
  $CC $SANITIZER_FLAGS $DEBUG_FLAGS "$@" -Imayhem/build-repro/src "$srcf" \
    mayhem/build-repro/standalone_main.o mayhem/build-fuzz/lsan_off.o \
    mayhem/build-repro/src/libluajit.a -lm -ldl -o "/mayhem/$name-standalone"
}

harness fuzz_exec_jit      fuzz_exec.c
harness fuzz_exec_interp   fuzz_exec.c -DFUZZ_JIT_OFF
harness fuzz_parse_dump    fuzz_parse_dump.c
harness fuzz_cdef          fuzz_cdef.c
harness fuzz_buffer_decode fuzz_buffer_decode.c
harness fuzz_strlib        fuzz_strlib.c
harness fuzz_tonumber      fuzz_tonumber.c
