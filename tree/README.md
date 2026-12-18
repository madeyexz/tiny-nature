# Arbor

One tree in a light wind. The program generates all of the geometry, motion and light. It does not read any scene files. It sends 600 RGB frames to standard output. At 60 frames per second, they make one 10-second loop.

## Render a frame first

Use Linux on x86-64 with SSE4.1. From this directory, run `./build.sh` with GNU C++ installed. If you downloaded the Linux release archive, you can use the included executable instead.

The executable needs no shared libraries. Allow about 1.1 GiB of memory per renderer. This is an offline render. On a single CPU thread, the full loop can take several hours.

Use FFmpeg to save frame 0 as a PNG:

```sh
./arbor 0 1 | ffmpeg -v error -f rawvideo -pixel_format rgb24 -video_size 2160x2160 -i - -frames:v 1 arbor.png
```

Run `./render.sh` to make `arbor.mp4`. This script requires FFmpeg with libx264. It replaces any existing file with that name. Use `./render.sh 0 60` for the first second only. The first number is the first frame to render. The second is the first frame to omit.

## Split the work

The release binary uses GCC 14.2. The fixed seeds reproduce the tree each time you run this binary. Compiler versions and floating-point optimizations can change the result.

For two workers, run `./arbor 0 300 > a.rgb` and `./arbor 300 600 > b.rgb` in separate terminals. Then use `cat a.rgb b.rgb` in place of `./arbor "$@"` in the FFmpeg pipeline in `render.sh`. The raw files need 8,398,080,000 bytes in total. Each frame is 13,996,800 bytes, with red, green and blue bytes in that order, starting at the upper left.

## How the wind reaches the leaves

The same gust moves through the grass and the crown. A heavy bough bends slowly. The shoots inherit its rotation, then bend further. Each leaf turns on its stem. The wind uses whole cycles over ten seconds, so the next pose after frame 599 is frame 0.

The renderer traces the trunk as one continuous surface. The leaves cast shadows with the same outline that the camera sees. Two light fields estimate the sky light and the sunlight that passes through the crown. Each frame combines two wind poses, each sampled on a 6480 × 6480 grid. The camera averages the light before applying its tone curve.
