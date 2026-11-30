#!/usr/bin/env bash
# mayhem/build.sh — qalculate-gtk: fuzz harnesses over the GNOME Shell search provider
# (src/searchprovider.cc) plus a functional self-test of the same code built with normal flags.
# libqalculate comes prebuilt (static, uninstrumented) from /opt/toolchains/deps (see mayhem/Dockerfile).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
cd "$SRC"

LQ=$(ls -d /opt/toolchains/deps/libqalculate-* | sort -V | tail -1)
export PKG_CONFIG_PATH="$LQ/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
B="$SRC/mayhem/build"          # gitignored by mayhem/.gitignore
mkdir -p "$B"

# The D-Bus skeleton searchprovider.cc includes, generated exactly as src/Makefile.am does.
(cd "$B" && gdbus-codegen --c-namespace Shell --generate-c-code gnome-search-provider2 \
    --interface-prefix org.gnome.Shell. "$SRC/data/org.gnome.ShellSearchProvider2.xml")

CPPFLAGS="-DHAVE_UNORDERED_MAP=1 -DGETTEXT_PACKAGE=\"qalculate-gtk\" -I$B -I$SRC/src -I$SRC/mayhem \
  $(pkg-config --cflags gtk+-3.0 gio-unix-2.0 libqalculate)"
LIBS="$(pkg-config --static --libs libqalculate) $(pkg-config --libs gtk+-3.0 gio-unix-2.0) -lstdc++"

# 1) Sanitized project code (searchprovider.cc and its generated skeleton), compiled twice: with
#    SanCov (-fsanitize=fuzzer-no-link) for the libFuzzer binaries, and without for the standalone
#    reproducers (which link no fuzzer runtime).
FUZZ="$SANITIZER_FLAGS $DEBUG_FLAGS -O1"
$CXX $FUZZ -c "$SRC/mayhem/lsan_off.cc" -o "$B/lsan_off.o"
$CC  $FUZZ -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"
for v in fuzz standalone; do
  F="$FUZZ"; [ "$v" = fuzz ] && F="$FUZZ -fsanitize=fuzzer-no-link"
  $CC  $F $CPPFLAGS -c "$B/gnome-search-provider2.c" -o "$B/gsp2.$v.o"
  $CXX $F $CPPFLAGS -std=gnu++17 -Dmain=qsp_main -c "$SRC/src/searchprovider.cc" -o "$B/searchprovider.$v.o"
  for h in fuzz_search_terms fuzz_search_cfg; do
    $CXX $F $CPPFLAGS -std=gnu++17 -c "$SRC/mayhem/$h.cc" -o "$B/$h.$v.o"
  done
done
# 1b) The GTK application itself (every qalculate_gtk_SOURCES file of src/Makefile.am, main renamed)
#     for fuzz_gtk_cfg, which calls its startup configuration reader. config.h carries the few
#     definitions configure would write; ui.c/flags.c are generated as src/Makefile.am does.
cat > "$B/config.h" <<'H'
#define HAVE_UNORDERED_MAP 1
#define VERSION "5.13.0"
#define GETTEXT_PACKAGE "qalculate-gtk"
#define PACKAGE_DATA_DIR "/usr/share"
#define PACKAGE_DOC_DIR "/usr/share/doc/qalculate-gtk"
#define PACKAGE_LOCALE_DIR "/usr/share/locale"
H
glib-compile-resources --generate-source --target="$B/ui.c" --sourcedir="$SRC/data" "$SRC/data/ui.gresource.xml"
glib-compile-resources --generate-source --target="$B/flags.c" --sourcedir="$SRC/data/flags" "$SRC/data/flags.gresource.xml"
GTK_SRCS=$(sed -n '/^qalculate_gtk_SOURCES/,/^$/p' "$SRC/src/Makefile.am" | grep -o '[a-z_]*\.cc')
GTKCPP="-DHAVE_CONFIG_H -I$B -I$SRC/src $(pkg-config --cflags gtk+-3.0 libqalculate)"
export B GTKCPP CXX SRC
for v in fuzz standalone; do
  F="$FUZZ"; [ "$v" = fuzz ] && F="$FUZZ -fsanitize=fuzzer-no-link"
  mkdir -p "$B/gtk.$v"
  printf '%s\n' $GTK_SRCS | F="$F" xargs -P"$MAYHEM_JOBS" -I{} sh -c \
    'd=""; [ "{}" = main.cc ] && d="-Dmain=qgtk_main"; $CXX $F $GTKCPP -std=gnu++17 $d -c "$SRC/src/{}" -o "$B/gtk.'$v'/{}.o"'
  $CC $F $(pkg-config --cflags gtk+-3.0) -c "$B/ui.c" -o "$B/gtk.$v/ui.c.o"
  $CC $F $(pkg-config --cflags gtk+-3.0) -c "$B/flags.c" -o "$B/gtk.$v/flags.c.o"
  $CXX $F $GTKCPP -std=gnu++17 -c "$SRC/mayhem/fuzz_gtk_cfg.cc" -o "$B/fuzz_gtk_cfg.$v.o"
done
for n in $GTK_SRCS; do [ -f "$B/gtk.fuzz/$n.o" ] && [ -f "$B/gtk.standalone/$n.o" ] || { echo "missing object for $n" >&2; exit 1; }; done
$CXX $FUZZ $LIB_FUZZING_ENGINE "$B/fuzz_gtk_cfg.fuzz.o" "$B"/gtk.fuzz/*.o "$B/lsan_off.o" $LIBS -o "$SRC/fuzz_gtk_cfg"
$CXX $FUZZ "$B/standalone_main.o" "$B/fuzz_gtk_cfg.standalone.o" "$B"/gtk.standalone/*.o "$B/lsan_off.o" $LIBS \
    -o "$SRC/fuzz_gtk_cfg-standalone"

for h in fuzz_search_terms fuzz_search_cfg; do
  $CXX $FUZZ $LIB_FUZZING_ENGINE "$B/$h.fuzz.o" "$B/searchprovider.fuzz.o" "$B/gsp2.fuzz.o" "$B/lsan_off.o" \
      $LIBS -o "$SRC/$h"
  $CXX $FUZZ "$B/standalone_main.o" "$B/$h.standalone.o" "$B/searchprovider.standalone.o" "$B/gsp2.standalone.o" \
      "$B/lsan_off.o" $LIBS -o "$SRC/$h-standalone"
done

# 2) Functional self-test with normal flags (no sanitizers), run by mayhem/test.sh.
NORM="-O2 $COVERAGE_FLAGS"
$CC  $NORM $CPPFLAGS -c "$B/gnome-search-provider2.c" -o "$B/gsp2.test.o"
$CXX $NORM $CPPFLAGS -std=gnu++17 -Dmain=qsp_main -c "$SRC/src/searchprovider.cc" -o "$B/searchprovider.test.o"
$CXX $NORM $CPPFLAGS -std=gnu++17 "$SRC/mayhem/qsp_selftest.cc" "$B/searchprovider.test.o" "$B/gsp2.test.o" \
    $LIBS -o "$B/qsp_selftest"
echo "build.sh: OK"
