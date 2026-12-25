#!/bin/bash
# usage: sheet.sh <dir> <first_seed> <count> <out.png>  (label + tile thumbnails)
dir=$1; first=$2; count=$3; out=$4
tmp=$(mktemp -d)
for ((i=0;i<count;i++)); do
  s=$((first+i)); f=$(printf "%s/seed_%05d.png" "$dir" "$s")
  ffmpeg -loglevel error -y -i "$f" -vf "drawtext=text='$s':x=6:y=6:fontsize=18:fontcolor=white@0.8" "$tmp/$(printf %03d $i).png"
done
ffmpeg -loglevel error -y -framerate 1 -i "$tmp/%03d.png" -vf "scale=320:180,tile=8x$(( (count+7)/8 )):padding=2" -frames:v 1 "$out"
rm -rf "$tmp"
