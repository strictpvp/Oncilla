#!/bin/bash
# Builds a static Qt with only the features Oncilla uses, which makes oncilla.exe much smaller.
# Usage: build_small_qt.sh <qtbase source> <toolchain file> <target folder>
set -e
[ $# = 3 ] || { sed -n '3s/^# //p' "$0"; exit 1; }
source=$(realpath "$1") toolchain=$(realpath "$2") target=$(realpath -m "$3")
build="$target-build"
patch -N -p1 -d "$source" < "$(dirname "$0")/small_qt.patch" || true

off="glib icu zstd system_zlib openssl dbus network sql xml testlib printsupport concurrent
opengl vulkan freetype jpeg gif ico
timezone timezone_locale jalalicalendar hijricalendar islamiccivilcalendar mimetype xmlstream
itemmodel itemviews combobox completer filesystemmodel filedialog fontdialog inputdialog progressdialog errormessage wizard
graphicsview graphicseffect textedit textbrowser syntaxhighlighter mdiarea dockwidget mainwindow toolbar toolbox tabwidget tabbar
statusbar splashscreen splitter calendarwidget datetimeedit keysequenceedit lcdnumber dial undocommand undostack undogroup undoview
whatsthis scroller systemtrayicon movie pdf textodfwriter textmarkdownreader textmarkdownwriter texthtmlparser
imageformat_bmp imageformat_ppm imageformat_xbm imageformat_xpm style_windowsvista style_windows11 tuiotouch sessionmanager"
options=()
for name in $off; do options+=("-DFEATURE_$name=OFF"); done

cmake -S "$source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel \
    -DCMAKE_TOOLCHAIN_FILE="$toolchain" -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY \
    -DQT_HOST_PATH="${QT_HOST_PATH:-/usr}" -DCMAKE_INSTALL_PREFIX="$target" \
    -DBUILD_SHARED_LIBS=OFF -DFEATURE_optimize_size=ON -DFEATURE_static_runtime=ON \
    -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TESTS=OFF -DQT_BUILD_TOOLS_WHEN_CROSSCOMPILING=OFF \
    -DFEATURE_system_{pcre2,png,harfbuzz,doubleconversion,libb2}=OFF "${options[@]}"
ninja -C "$build" -j "${JOBS:-6}"
cmake --install "$build"
