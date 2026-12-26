#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
set -eu

src=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
qml_app=mosaico-spark
. "$src/../qml-wscons-rv32.sh"
python=${PYTHON:-$HOST_PREFIX/bin/python3.15}
freetype=$HOST_PREFIX/lib/libfreetype.so
[ -e "$freetype" ] || freetype=${freetype%.so}.dylib
translation=$src/i18n/spark_ru.ts
qml_scene "$src/Spark.qml" spark --pack-images --pngtopam "$HOST_PREFIX/bin/pngtopam" \
    --freetype "$freetype" --ts "$translation" --header "$qml_generated/$qml_app.h"
# The fonts and icons for the pages that the program draws are in a scene of
# their own.
"$python" "$EMBER_SDK_SOURCE/scripts/qml-compile.py" "$src/Kit.qml" --name kit \
    -o "$qml_generated/$qml_app-kit.c" --header "$qml_generated/$qml_app-kit.h" \
    --pack-images --pngtopam "$HOST_PREFIX/bin/pngtopam" \
    --freetype "$freetype" --ts "$translation"
qml_object "$qml_generated/$qml_app-kit.c" "$qml_objs/kit.o"
"$python" "$EMBER_SDK_SOURCE/scripts/qml-translate.py" "$translation" \
    --name spark --check-printf -o "$qml_generated/$qml_app-ts.c" \
    --header "$qml_generated/$qml_app-ts.h"
qml_object "$qml_generated/$qml_app-ts.c" "$qml_objs/ts.o"
# Most of the time goes to the blend loops, so do not build them for size.
qml_object "$qml_runtime/eqml.c" "$qml_objs/eqml.o" -O2
qml_object "$src/../qml-qt-tests/device/mousearea.c" "$qml_objs/app.o" \
    -DSCENE_SYMBOL=eqml_spark -DSCENE_NAME="\"$qml_app\"" \
    -DSCENE_PROGRAM='"spark.h"' -I"$src"
for unit in spark settings wifi device talk say status slots; do
	qml_object "$src/$unit.c" "$qml_objs/$unit.o" -D_NETBSD_SOURCE
done
qml_object "$src/panel.c" "$qml_objs/panel.o" -O2 -D_NETBSD_SOURCE
qml_object "$src/jpeg.c" "$qml_objs/jpeg.o" -O2 -I"$src/../mosaico-showcase"
qml_object "$src/camera.c" "$qml_objs/camera.o" -I"$src/../mosaico-showcase"
qml_object "$src/../mosaico-showcase/camera-picture.c" \
    "$qml_objs/camera-picture.o" -O2
qml_link "$qml_objs/app.o" "$qml_objs/spark.o" "$qml_objs/camera.o" \
    "$qml_objs/camera-picture.o" "$qml_objs/settings.o" "$qml_objs/wifi.o" \
    "$qml_objs/device.o" "$qml_objs/panel.o" "$qml_objs/kit.o" \
    "$qml_objs/ts.o" \
    "$qml_objs/talk.o" "$qml_objs/jpeg.o" "$qml_objs/say.o" \
    "$qml_objs/status.o" "$qml_objs/slots.o"
