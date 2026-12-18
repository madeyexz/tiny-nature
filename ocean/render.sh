#!/usr/bin/env bash
set -euo pipefail
./pelagic | ffmpeg -hide_banner -loglevel error -stats -stats_period 15 -y \
    -f rawvideo -pixel_format rgb24 -video_size 1200x1200 -framerate 60 -i - \
    -vf 'transpose=0,scale=out_color_matrix=bt709,format=yuv420p' \
    -colorspace bt709 -color_primaries bt709 -color_trc bt709 \
    -c:v libx264 -preset fast -crf 16 -movflags +faststart pelagic.mp4
