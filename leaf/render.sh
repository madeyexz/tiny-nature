#!/usr/bin/env bash
# Run from the extracted directory. Example: ./render.sh 0 60
set -euo pipefail
./leaf "$@" | ffmpeg -hide_banner -loglevel error -stats -stats_period 20 -y \
    -f rawvideo -pixel_format rgb24 -video_size 2160x2160 -framerate 60 -i - \
    -vf 'scale=out_color_matrix=bt709,format=yuv420p' \
    -colorspace bt709 -color_primaries bt709 -color_trc bt709 \
    -c:v libx264 -threads 2 -preset medium -g 600 -bf 0 -crf 14 \
    -movflags +faststart leaf.mp4
