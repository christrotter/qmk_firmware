#!/bin/sh
# Copyright 2026 Chris Trotter (@christrotter)
# SPDX-License-Identifier: GPL-2.0-or-later
# renders a keymap screen on the mac with qmk's own quantum painter, pixel for pixel: render.sh <scene> [out.png]
# <scene> is a file in scenes/ (render.sh --list); out defaults to $TMPDIR/<scene>.png. builds in a temp dir with the
# system cc; nothing lands in the repo. MAP_DEBUG=1 (any value) defines MAP_DEBUG for printf debugging
set -e
here=$(cd "$(dirname "$0")" && pwd)
if [ "$1" = "--list" ] || [ -z "$1" ]; then
    ls "$here/scenes" | sed 's/\.c$//'
    [ -n "$1" ] || { echo "usage: render.sh <scene> [out.png]" >&2; exit 1; }
    exit 0
fi
scene="$here/scenes/$1.c"
[ -f "$scene" ] || { echo "no scene $1 (render.sh --list)" >&2; exit 1; }
kb=$(cd "$here/../.." && pwd)
qmk=$(cd "$kb/../../.." && pwd)
km="$kb/keymaps/christrotter"
out=${2:-${TMPDIR:-/tmp}/$1.png}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
qp="$qmk/quantum/painter"
surf="$qmk/drivers/painter/generic"
comms="$qmk/drivers/painter/comms"
cc ${MAP_DEBUG:+-DMAP_DEBUG} -std=gnu11 -O1 -w -DQUANTUM_PAINTER_ENABLE -DQUANTUM_PAINTER_SURFACE_ENABLE \
    -DQUANTUM_PAINTER_DUMMY_COMMS_ENABLE -DSURFACE_NUM_DEVICES=1 -DQUANTUM_PAINTER_NUM_FONTS=2 \
    -DQUANTUM_PAINTER_NUM_IMAGES=8 -DQUANTUM_PAINTER_LOAD_FONTS_TO_RAM=FALSE \
    -I"$here" -I"$here/stub" -I"$km" -I"$qp" -I"$surf" -I"$comms" -I"$qmk/quantum" -I"$qmk/quantum/unicode" -I"$qmk/platforms" \
    "$scene" "$qp/qp.c" "$qp/qp_internal.c" "$qp/qp_stream.c" "$qp/qgf.c" "$qp/qff.c" "$qp/qp_comms.c" "$comms/qp_comms_dummy.c" \
    "$qp/qp_draw_core.c" "$qp/qp_draw_codec.c" "$qp/qp_draw_circle.c" "$qp/qp_draw_ellipse.c" "$qp/qp_draw_image.c" "$qp/qp_draw_text.c" \
    "$surf/qp_surface_common.c" "$surf/qp_surface_rgb565.c" "$qmk/quantum/color.c" "$qmk/quantum/unicode/utf8.c" \
    "$km/graphics/vt323-24.qff.c" "$km/graphics/vt323-54.qff.c" -lm -o "$work/render"
"$work/render" "$work"
python3 "$here/topng.py" "$work" "$out"
