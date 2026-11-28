#!/bin/sh
# Assemble a render assets dir: the card's assets (linked, not copied) plus the
# icon packs built by tools/icons/build_icon_packs.py.
#   sh tools/render/make_assets.sh CARD_ASSETS PACKS_ROOT OUT
set -eu
SRC=${1:?card assets}; PACKS=${2:?packs root containing icons/packs}; OUT=${3:?out}
mkdir -p "$OUT/icons"
for f in "$SRC"/*; do
	n=${f##*/}
	[ "$n" = icons ] && continue
	ln -sfn "$f" "$OUT/$n"
done
for f in "$SRC"/icons/*; do ln -sfn "$f" "$OUT/icons/${f##*/}"; done
ln -sfn "$PACKS/icons/packs" "$OUT/icons/packs"
echo "$OUT"
