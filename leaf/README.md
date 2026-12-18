# Arbor: one leaf

The camera follows one of 118,904 leaves in a light breeze. The renderer makes 600 frames at 2160 × 2160. Play them at 60 frames per second for a 10-second loop.

The `leaf` executable is a static Linux x86-64 program. It needs SSE4.1 and about 340 MiB of free memory. It runs on the CPU without a C runtime, graphics library, or external scene files. It writes raw RGB to standard output. FFmpeg encodes the video separately.

## Render the close-up

From this directory, run `./build.sh` with GNU C++ installed. If you downloaded the Linux release archive, you can use the included executable instead. To save the first frame as a PNG, use:

```sh
./leaf 0 1 | ffmpeg -v error -f rawvideo -pixel_format rgb24 -video_size 2160x2160 -i - -frames:v 1 leaf.png
```

Run `./render.sh` for the full loop or `./render.sh 0 60` for the first second. Both commands replace `leaf.mp4`. You need FFmpeg with libx264. This is an offline render. Playback at 60 fps does not require the renderer.

The arguments specify the first frame to include and the first frame to omit. Each frame contains 13,996,800 bytes in RGB order, starting at the top left. If you render ranges separately, concatenate their raw output in frame order before you encode it.

The release binary uses GCC 14.2. Other compilers or floating-point settings can change the result.

## How the close-up works

The tree uses the same growth seed as the wide shot. The wind moves the large branches first. Each shoot inherits its parent's rotation. Each leaf also turns on its stem. This shot reduces the fast part of the wind so that you can see the leaf bend.

The camera follows the slow motion of the branch. It leaves the faster flutter visible. The renderer generates veins, small brown spots and serrated edges in the leaf's own coordinates. They stay in place as the leaf curls.

Light passes through the blade. Other leaves cast moving shadows across it. A simulated circular aperture spreads light from points outside the focus plane. The renderer combines that light before it converts the image to 8-bit color.
