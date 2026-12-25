#!/bin/bash
# Renders Little Light at 1920x1080, 30 fps, with its music -> little_light.mp4
#
# The picture is rendered in twelve pieces of five seconds (pieces/00.mp4 ...),
# so that after changing something only the pieces you delete are rendered
# again. Then the pieces are joined and the music is added.
set -euo pipefail
cd "$(dirname "$0")"
make -s
mkdir -p pieces

for i in $(seq 0 11); do
    piece=$(printf "pieces/%02d.mp4" "$i")
    if [ ! -f "$piece" ]; then
        first=$((i * 150))
        ./little_light film $first $((first + 149)) 2>> pieces/render.log |
            ffmpeg -loglevel error -y \
                -f rawvideo -pix_fmt rgb24 -s 1920x1080 -r 30 -i - \
                -vf "scale=out_color_matrix=bt709:out_range=tv" \
                -c:v libx264 -preset slow -crf 15 -g 30 -pix_fmt yuv420p \
                -colorspace bt709 -color_primaries bt709 -color_trc bt709 \
                "$piece.part.mp4"
        mv "$piece.part.mp4" "$piece"
        echo "rendered $piece"
    fi
done

python3 soundtrack.py soundtrack.wav

for i in $(seq 0 11); do printf "file '%02d.mp4'\n" "$i"; done > pieces/list.txt
ffmpeg -loglevel error -y -f concat -i pieces/list.txt -i soundtrack.wav \
    -map 0:v -map 1:a -c:v copy -c:a aac -b:a 256k -movflags +faststart \
    -shortest little_light.mp4
echo "done: $(pwd)/little_light.mp4"
