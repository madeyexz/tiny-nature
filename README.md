# Tiny Nature

<p align="center">
  <a href="leaf/"><img src="previews/leaf.webp" width="33%" alt="A shadow crosses a backlit leaf as it twists on its stem"></a><a href="tree/"><img src="previews/tree.webp" width="33%" alt="A gust moves through a tree and the grass below it"></a><a href="ocean/"><img src="previews/ocean.webp" width="33%" alt="Sunlight glints on ripples as the camera rises with the swell"></a>
</p>

<p align="center">
  Download the 60 fps loops:
  <a href="https://github.com/madeyexz/tiny-nature/releases/download/v1.0.0/leaf.mp4">Leaf</a> ·
  <a href="https://github.com/madeyexz/tiny-nature/releases/download/v1.0.0/tree.mp4">Tree</a> ·
  <a href="https://github.com/madeyexz/tiny-nature/releases/download/v1.0.0/ocean.mp4">Ocean</a>
</p>

## About

Three CPU renderers totaling **119 KiB** generate a leaf, a tree, and an ocean without external assets.

## The tree renderer fits in nine rows of pixels

At 2160 pixels per row and three bytes per pixel, nine rows of the tree video take 58,320 bytes before compression. The entire tree executable takes **56,232 bytes**. It stores the rules for growing the tree, moving it in the wind, and lighting the meadow. It loads no meshes, textures, or recorded motion.

All three programs run without a graphics library or C runtime. They use Linux system calls to send raw pixels to FFmpeg, which encodes the video. **60 fps is the playback rate.** On one CPU core, the tree can take hours to render ten seconds of footage.

| Scene | Language | Linux executable | Frame size |
| :--- | :--- | ---: | ---: |
| [Leaf](leaf/) | C++17 | 54,408 bytes | 2160 × 2160 |
| [Tree](tree/) | C++17 | 56,232 bytes | 2160 × 2160 |
| [Ocean](ocean/) | C | 11,168 bytes | 1200 × 1200 |

## The close-up follows one of the tree’s 118,904 leaves

The leaf and tree programs use the same random seeds to grow the same tree. In the wide shot, the renderer uses [one outline](tree/canopy.h#L81-L89) for each leaf and its shadow. In the close-up, it builds a [mesh of 16,128 triangles](leaf/branch.h#L263-L264) for [leaf 19,261](leaf/wind.cpp#L6) alone.

Watch the shadow cross the leaf. The veins and brown spots stay fixed as the surface curls. The renderer [places them on the leaf](leaf/botany.h) before the wind bends it. The [camera follows the slow sway](leaf/optics.h#L175-L197) of the branch, so you can still see the leaf flutter.

## One gust moves the grass, branches, and leaves

The wind reaches each part of the meadow at a different time. Each branch [inherits its parent’s rotation](tree/growth.h#L84-L117), then bends further without stretching. Each leaf twists on its own stem. That lets the crown sway as a whole while individual leaves catch the sun.

Tiny gaps between leaves can flicker as they cross a pixel. To reduce that flicker, the renderer draws the canopy [twice per frame](tree/wind.cpp#L197-L211) on a 6480 × 6480 grid. Each output pixel covers a [3 × 3 block](tree/camera.h#L25-L31) at two points in time. The renderer averages those 18 light samples before converting the result to 8-bit color.

## The ocean loops without a crossfade

The ocean renderer combines three wave fields, from long swells to fine ripples. It [rounds each wave’s frequency](ocean/pelagic.c#L108-L122) so the wave completes a whole number of cycles in ten seconds. The waves travel at different speeds, but they all return to their starting phase together.

An inverse fast Fourier transform turns those waves into surface heights and sideways motion. The [slope of each patch](ocean/pelagic.c#L183-L234) determines which part of the sky it reflects. Where the surface bunches up, foam appears. A crest can block the sun and cut off a glint on the wave behind it.

The renderer writes the image one column at a time. It keeps just [nine columns](ocean/pelagic.c#L278-L304) in a rolling buffer to soften bright glints before sending the pixels to FFmpeg.

## Render a scene

Use Linux on x86-64 with SSE4.1, Bash, GCC, G++, and FFmpeg with libx264. From the repository root, render the first second of the close-up:

```sh
cd leaf
./build.sh
./render.sh 0 60
```

Open `leaf.mp4`. Run `./render.sh` without arguments to render all 600 frames. The [tree](tree/) accepts the same frame ranges. The [ocean](ocean/) always renders the full loop.

The [release](https://github.com/madeyexz/tiny-nature/releases/tag/v1.0.0) includes all three videos and the Linux executables measured above.
