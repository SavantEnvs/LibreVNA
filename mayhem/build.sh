#!/usr/bin/env bash
# mayhem/build.sh — build the LibreVNA-GUI sources (minus main.cpp) as a sanitized static
# library with upstream's own qmake project, link the libFuzzer harnesses in mayhem/harnesses/
# against it (fuzzer + -standalone reproducer each), and build upstream's QtTest suite
# (LibreVNA-Test) with normal flags for mayhem/test.sh. Re-runnable, offline (Qt and libusb come
# from apt in the image). Everything is written under mayhem/build/ (gitignored).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

SRC="${SRC:-/mayhem}"
GUI="$SRC/Software/PC_Application/LibreVNA-GUI"
OUT="$SRC/mayhem/build"
BIN="$OUT/bin"
mkdir -p "$OUT/gui" "$OUT/test" "$BIN"

# libFuzzer coverage for the project code; the harness link adds the fuzzer runtime.
# Three UBSan checks are relaxed, each only where its benign upstream pattern lives (ASan and the rest
# of UBSan stay halting everywhere; float-cast-overflow stays on outside muparserx):
#  - bool/enum, GUI library + harnesses: Util/qpointervariant.h copies every setting into a QVariant
#    from members that are not yet initialized, when Preferences and each Savable register their
#    settings (startup). That code is a header template inlined into every TU that registers
#    settings, so it cannot be narrowed to one source file.
#  - float-cast-overflow, two places only (mayhem/ubsan_float_cast.mk):
#    - the vendored muparserx (Traces/Math/parser/mp*.cpp) tests "is this double an integer" with
#      (int)val == val (mpValue.cpp, mpOprtBinCommon.cpp), so every literal or result beyond 2^31
#      trips it;
#    - Generator/generator.cpp:36 (Generator::deactivate) saves the output level, -10 dBm by
#      default, as unsigned long long, so every setup with a Generator mode trips it when the next
#      LoadSetup deactivates the mode.
UBSAN_RELAX="" ; FLOAT_CAST_RELAX=""
case "$SANITIZER_FLAGS" in *undefined*)
    UBSAN_RELAX="-fno-sanitize=bool,enum" ; FLOAT_CAST_RELAX="-fno-sanitize=float-cast-overflow" ;;
esac
FUZZ_CFLAGS="$SANITIZER_FLAGS $UBSAN_RELAX -fsanitize=fuzzer-no-link $DEBUG_FLAGS"

# 1) The GUI code as a static library, sanitized + instrumented (upstream's .pro, made a lib).
#    -after applies the overrides after the .pro so TEMPLATE/SOURCES changes stick.
#    CONFIG+=release makes qmake define QT_NO_DEBUG, which compiles every Q_ASSERT out;
#    QT_FORCE_ASSERTS keeps upstream's Q_ASSERT/Q_ASSERT_X checks live in the fuzzed code.
cd "$OUT/gui"
qmake6 "$GUI/LibreVNA-GUI.pro" -after "TEMPLATE=lib" "CONFIG+=staticlib" "CONFIG-=debug_and_release" \
    "CONFIG+=release" "DEFINES+=QT_FORCE_ASSERTS" "SOURCES-=main.cpp" "TARGET=librevna" \
    "QMAKE_CC=$CC" "QMAKE_CXX=$CXX" "QMAKE_LINK=$CXX" \
    "QMAKE_CFLAGS_RELEASE=-O1" "QMAKE_CXXFLAGS_RELEASE=-O1" \
    "QMAKE_CFLAGS+=$FUZZ_CFLAGS" "QMAKE_CXXFLAGS+=$FUZZ_CFLAGS"
make -j"$MAYHEM_JOBS" -f Makefile -f "$SRC/mayhem/ubsan_float_cast.mk" \
    GUI_DIR="$GUI" FLOAT_CAST_RELAX="$FLOAT_CAST_RELAX"

# 2) Harnesses.
QT_CFLAGS="$(pkg-config --cflags Qt6Widgets Qt6Network Qt6Svg Qt6Gui Qt6Core)"
QT_LIBS="$(pkg-config --libs Qt6Widgets Qt6Network Qt6Svg Qt6Gui Qt6Core)"
HARNESS_CXXFLAGS="-std=c++17 -fPIC -DQT_FORCE_ASSERTS $QT_CFLAGS -I$GUI -I$GUI/Util -I$GUI/VNA/Deembedding -I$GUI/Calibration -I$OUT/gui \
    -Wno-deprecated -Wno-deprecated-declarations"
LIBS="$OUT/gui/liblibrevna.a $QT_LIBS -lusb-1.0 -lpthread"

$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$OUT/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/standalone_main.o"

for h in protocol_decode touchstone csv calkit calibration packetlog expression setup scpi; do
    $CXX $FUZZ_CFLAGS $HARNESS_CXXFLAGS -c "$SRC/mayhem/harnesses/fuzz_$h.cpp" -o "$OUT/fuzz_$h.o"
    $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OUT/fuzz_$h.o" "$OUT/lsan_off.o" $LIBS \
        -o "$BIN/fuzz_$h"
    $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$OUT/fuzz_$h.o" "$OUT/standalone_main.o" "$OUT/lsan_off.o" $LIBS \
        -o "$BIN/fuzz_$h-standalone"
done

# 3) Upstream's unit tests (LibreVNA-Test), normal flags, separate tree.
cd "$OUT/test"
qmake6 "$SRC/Software/PC_Application/LibreVNA-Test/LibreVNA-Test.pro" -after "CONFIG-=debug_and_release" \
    "CONFIG+=release" "QMAKE_CC=$CC" "QMAKE_CXX=$CXX" "QMAKE_LINK=$CXX" \
    "QMAKE_CFLAGS+=$COVERAGE_FLAGS" "QMAKE_CXXFLAGS+=$COVERAGE_FLAGS" "QMAKE_LFLAGS+=$COVERAGE_FLAGS"
make -j"$MAYHEM_JOBS"
test -x "$OUT/test/LibreVNA-Test"
