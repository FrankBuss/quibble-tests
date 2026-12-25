#!/bin/bash
# Renders the film at 1920x1080/30fps and muxes the soundtrack -> verses.mp4
set -euo pipefail
cd "$(dirname "$0")"
make -s
python3 soundtrack.py soundtrack.wav
./verses render 2> render.log | ffmpeg -loglevel error -y \
    -f rawvideo -pix_fmt rgba -s 1920x1080 -r 30 -i - \
    -i soundtrack.wav \
    -map 0:v -map 1:a \
    -vf "scale=out_color_matrix=bt709:out_range=tv" \
    -c:v libx264 -preset slow -crf 17 -tune film -pix_fmt yuv420p \
    -colorspace bt709 -color_primaries bt709 -color_trc bt709 \
    -c:a aac -b:a 256k -movflags +faststart -shortest \
    verses.mp4
echo "done: $(pwd)/verses.mp4"
