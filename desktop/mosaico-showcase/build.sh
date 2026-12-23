#!/bin/sh
# SPDX-License-Identifier: BSD-2-Clause
set -eu

src=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
qml_app=mosaico-showcase
. "$src/../qml-wscons-rv32.sh"
qml_scene "$src/Showcase.qml" showcase --pngtopam "$HOST_PREFIX/bin/pngtopam"
# Most of the time goes to the blend loops, so do not build them for size.
qml_object "$qml_runtime/eqml.c" "$qml_objs/eqml.o" -O2
qml_object "$src/../qml-qt-tests/device/mousearea.c" "$qml_objs/app.o" \
    -DSCENE_SYMBOL=eqml_showcase -DSCENE_NAME="\"$qml_app\""
qml_link "$qml_objs/app.o"
