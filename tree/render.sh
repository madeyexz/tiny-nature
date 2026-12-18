#!/usr/bin/env bash
# Run from the extracted directory. Example: ./render.sh 0 60
set -euo pipefail
# Keep the loop in one group of pictures. Use finer quantization near the
# cut so that the first keyframe does not cause a visible change in detail.
zones='0,3,q=8/4,7,q=11/8,11,q=14/12,15,q=17/16,19,q=20/580,583,q=20/584,587,q=17/588,591,q=14/592,595,q=11/596,599,q=8'
./arbor "$@" | ffmpeg -hide_banner -loglevel error -stats -stats_period 20 -y \
    -f rawvideo -pixel_format rgb24 -video_size 2160x2160 -framerate 60 -i - \
    -vf 'scale=out_color_matrix=bt709,format=yuv420p' \
    -colorspace bt709 -color_primaries bt709 -color_trc bt709 \
    -c:v libx264 -threads 2 -preset medium -g 600 -bf 0 -crf 14 \
    -x264-params "zones=$zones" -movflags +faststart arbor.mp4
