# verses

A one-minute film (1920×1080, 30 fps, with sound) rendered with
[quibble](https://www.leioslabs.com/quibble/), a GPU metaprogramming framework built on OpenCL.
Every image is made of points from fractal flames (chaos game), with no meshes.
The score is synthesised in numpy.

## Requirements

Linux with an OpenCL GPU. On Debian/Ubuntu:

```
sudo apt install git cmake clang gcc make opencl-headers ocl-icd-opencl-dev \
                 python3-numpy python3-scipy ffmpeg
```

## 1. Install quibble (the exact version used)

```
git clone https://github.com/leios/quibble.git && cd quibble
git checkout 08390bcf907367078e80b78a1ce2df9e2b4988fb
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..   # run as your user: it copies scribbles to ~/.config/quibble
make && sudo make install && sudo ldconfig
qbinfo                                # lists OpenCL platforms/devices
```

The film uses platform 0, device 0. If `qbinfo` shows your GPU somewhere else, change
`qb_configure_program(&E->qp, 0, 0)` in `engine.c`.

## 2. Render

```
./render.sh      # builds, writes soundtrack.wav, renders verses.mp4
```

This takes about 20 minutes on a Quadro RTX 5000.

## Files

- `verses.qbl`: GPU code as a quibble scribble. The stanzas generate points, the verses
  plot them and the poems are the kernels (flame, text, tone map, glow, grade).
- `qv_types.h`: structs shared by the host and the GPU.
- `engine.c/h`: buffers, per-frame kernel runs, stroke font.
- `film.c/h`: the timeline (scenes, camera, dissolves, titles).
- `verses.c`: command line. `./verses` with no arguments lists the modes.
- `soundtrack.py`: the score.
- `sheet.sh`: tiles `./verses explore` thumbnails, for finding new flames.
