# Tiny Nature

The tree has 118,904 leaves. The close-up follows [one of them](leaf/wind.cpp#L6). The ocean fits in an 11 KB program.

| [Leaf](leaf/) | [Tree](tree/) | [Ocean](ocean/) |
| :---: | :---: | :---: |
| [![A shadow moves across a backlit leaf](previews/leaf.webp)](leaf/) | [![A tree sways in a sunny meadow](previews/tree.webp)](tree/) | [![Sunlight reflects off the swell](previews/ocean.webp)](ocean/) |
| C++ · 54,408 bytes | C++ · 56,232 bytes | C · 11,168 bytes |
| [2160 × 2160 MP4](https://github.com/madeyexz/tiny-nature/releases/download/v1.0.0/leaf.mp4) | [2160 × 2160 MP4](https://github.com/madeyexz/tiny-nature/releases/download/v1.0.0/tree.mp4) | [1200 × 1200 MP4](https://github.com/madeyexz/tiny-nature/releases/download/v1.0.0/ocean.mp4) |

These three programs were made with [Amp](https://ampcode.com/). Each renders a **10-second loop at 60 fps** on the CPU. The code generates everything from the veins on the leaf to the reflections on the waves. It needs no C runtime, graphics libraries, or external assets.

The sizes above refer to the Linux executables. The previews play at 15 fps. Download the MP4s for the full frame rate.

## Render the first second

Use Linux on x86-64 with SSE4.1, Bash, GCC, G++, and FFmpeg with libx264. Start in the repository root:

```sh
cd leaf
./build.sh
./render.sh 0 60
```

Open `leaf.mp4`. Run `./render.sh` without arguments for the full loop. The [tree](tree/) uses the same commands. The [ocean](ocean/) renders the full loop in one run.

These are offline renderers. A full tree render can take hours on one CPU core. To skip the render, [download the videos or Linux builds](https://github.com/madeyexz/tiny-nature/releases/tag/v1.0.0).

## Where the motion comes from

- [Leaf](leaf/optics.h): The camera follows the slow sway of the branch. Faster motion stays visible as the leaf twists on its stem.
- [Tree](tree/growth.h): Each shoot inherits the rotation of its parent branch. The same gust reaches different parts of the crown at different times.
- [Ocean](ocean/pelagic.c): Three wave fields combine long swells and fine ripples. Each wave completes a whole number of cycles in ten seconds.
