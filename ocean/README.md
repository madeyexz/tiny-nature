# Pelagic: ocean

The camera floats just above the waves. The renderer produces 600 frames at 1200 × 1200. At 60 frames per second they form a 10-second loop.

## Render the ocean

Use Linux on x86-64 with SSE4.1, GCC, Bash, and FFmpeg with libx264. From this directory, run:

```sh
./build.sh
./render.sh
```

The first command builds `pelagic`. The second writes `pelagic.mp4` and replaces any previous file with that name. The Linux release archive includes the executable, so you can skip the build if you use that archive.

## How the waves reflect light

The renderer combines three wave fields, about 23 m, 3.4 m, and 48 cm across. A fast Fourier transform converts the waves into a grid of heights and horizontal displacements. The surface slope determines which part of the sky each point reflects. Steep crests block sunlight and compression produces streaks of foam.

`pelagic` sends one column of RGB pixels at a time to standard output. This lets it filter highlights without holding the entire image in memory. FFmpeg transposes the columns and encodes the video.
