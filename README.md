# Quibble tests

Two one-minute films drawn with [Quibble](https://www.leioslabs.com/quibble/),
a GPU metaprogramming framework built on OpenCL. Both are rendered at
1920×1080 and 30 fps, with a soundtrack synthesised in numpy. This repository
holds the complete source of each: the GPU code, the C program that directs
it, the music and the render script.

| Film | Watch | Source |
| --- | --- | --- |
| verses | [youtube.com/watch?v=UeToyPY8TT0](https://www.youtube.com/watch?v=UeToyPY8TT0) | [`verses/`](verses/) |
| Little Light | [youtube.com/watch?v=_vBwBWSihG0](https://www.youtube.com/watch?v=_vBwBWSihG0) | [`little_light/`](little_light/) |

## verses

[![A frame from verses: the violet "orbit" flame](screenshots/verses.jpg)](https://www.youtube.com/watch?v=UeToyPY8TT0)

**[▶ Watch verses on YouTube](https://www.youtube.com/watch?v=UeToyPY8TT0)**

Four fractal flames in four movements: *drift*, *bloom*, *flow* and *orbit*.
Every image is made of points from the chaos game, with no meshes. One
scribble, `verses.qbl`, holds all the GPU code: the stanzas generate points,
the verses plot them, and the poems are the kernels for the flame, the text,
tone mapping, glow and grading.

Details and the file list are in [`verses/readme.md`](verses/readme.md).

## Little Light

[![A frame from Little Light: the little light shining under its blossoming tree](screenshots/little_light.jpg)](https://www.youtube.com/watch?v=_vBwBWSihG0)

**[▶ Watch Little Light on YouTube](https://www.youtube.com/watch?v=_vBwBWSihG0)**

A little light sits in the rain. A drop lands on its head, it hiccups a flash
of light, and where the light fell a sprout comes up. So it shines again, and
again, until there is a tree to sit under.

Everything here is a `circle_chaos` or a `rectangle_chaos` from Quibble's own
`chaos.qbl`, bent into raindrops, limbs, leaves and petals by a few small
verses. One run of a poem draws many things at once, which is how 900 leaves,
96 blossoms and 260 raindrops are one poem each. Only the shining of the
little light uses fractal flames.

How it is drawn, with code, is in
[`little_light/readme.md`](little_light/readme.md).

## Rendering them yourself

You need Linux with an OpenCL GPU. On Debian or Ubuntu:

```
sudo apt install git cmake clang gcc make opencl-headers ocl-icd-opencl-dev \
                 python3-numpy python3-scipy ffmpeg
```

Install Quibble, at the version both films were made with:

```
git clone https://github.com/leios/quibble.git && cd quibble
git checkout 08390bcf907367078e80b78a1ce2df9e2b4988fb
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..   # as your user: it copies the scribbles to ~/.config/quibble
make && sudo make install && sudo ldconfig
qbinfo                                # lists OpenCL platforms and devices
```

Then render either film from its folder:

```
cd verses && ./render.sh              # -> verses.mp4
cd little_light && ./render.sh        # -> little_light.mp4
```

Each takes about 20 minutes on a Quadro RTX 5000. Both use OpenCL platform 0,
device 0; if `qbinfo` shows your GPU somewhere else, the folder readmes say
which line to change.
