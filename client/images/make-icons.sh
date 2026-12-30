#!/bin/sh
# Makes the Windows (.ico) and Mac (.icns) icons, and the large icon the
# app shows (.png), from the two drawings:
#   signet-vibe.svg        32 pixels and larger
#   signet-vibe-small.svg  a simpler drawing for 24 pixels and smaller
# Run this after changing them.
# Needs rsvg-convert, ImageMagick and png2icns (on Ubuntu: librsvg2-bin,
# imagemagick and icnsutils).
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

drawing() { if [ "$1" -le 24 ]; then echo signet-vibe-small.svg; else echo signet-vibe.svg; fi; }

set --
for s in 16 20 24 32 40 48 64 128 256; do
	rsvg-convert -w $s -h $s "$(drawing $s)" -o "$tmp/win-$s.png"
	set -- "$@" "$tmp/win-$s.png"
done
convert "$@" signet-vibe.ico

rsvg-convert -w 512 -h 512 signet-vibe.svg -o signet-vibe.png

# Mac icons have a clear edge around them: the shape takes up 824 of 1024.
set --
for s in 16 32 128 256 512 1024; do
	inner=$(( (s * 824 + 512) / 1024 ))
	[ $(( (s - inner) % 2 )) -eq 0 ] || inner=$((inner + 1))
	rsvg-convert -w $inner -h $inner "$(drawing $inner)" -o "$tmp/inner.png"
	convert -size ${s}x${s} xc:none "$tmp/inner.png" -gravity center -composite \
		-define png:color-type=6 -depth 8 "$tmp/mac-$s.png"
	set -- "$@" "$tmp/mac-$s.png"
done
png2icns signet-vibe.icns "$@"
