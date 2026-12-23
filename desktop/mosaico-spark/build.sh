#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
set -eu

src=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
qml_app=mosaico-spark
. "$src/../qml-wscons-rv32.sh"
qml_scene "$src/Spark.qml" spark --pngtopam "$HOST_PREFIX/bin/pngtopam" \
    --header "$qml_generated/$qml_app.h"
# Most of the time goes to the blend loops, so do not build them for size.
qml_object "$qml_runtime/eqml.c" "$qml_objs/eqml.o" -O2
qml_object "$src/../qml-qt-tests/device/mousearea.c" "$qml_objs/app.o" \
    -DSCENE_SYMBOL=eqml_spark -DSCENE_NAME="\"$qml_app\"" \
    -DSCENE_PROGRAM='"spark.h"' -I"$src"
qml_object "$src/spark.c" "$qml_objs/spark.o"
qml_object "$src/camera.c" "$qml_objs/camera.o" -I"$src/../mosaico-showcase"
qml_object "$src/../mosaico-showcase/camera-picture.c" \
    "$qml_objs/camera-picture.o" -O2
qml_link "$qml_objs/app.o" "$qml_objs/spark.o" "$qml_objs/camera.o" \
    "$qml_objs/camera-picture.o"
