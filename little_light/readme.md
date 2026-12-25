# Little Light

A one-minute film (1920×1080, 30 fps, with music) drawn with
[Quibble](https://www.leioslabs.com/quibble/).

A little light sits in the rain. A drop lands on its head, it hiccups a
flash of light, and where the light fell a sprout comes up. So it shines
again, and again, until there is a tree to sit under.

## How it is drawn

Everything is a `circle_chaos` or a `rectangle_chaos` from Quibble's own
`chaos.qbl`, with a few small verses (`scribbles/moves.qbl`) applied to the
point before it is drawn. There are no stanzas of my own, no meshes and no
ray marching.

A raindrop is a disk with `pt.x *= 0.5 * (1 + pt.y)`, which is `taper` with
`tip = 0`, and a wobble:

```c
@SCALL circle_chaos(20, qcam, water | location = heart; radius = 1;){
    quibble_point_2D pt = _pt;
    @VCALL taper(pt | tip = 0;);
    @VCALL wobble(pt | amount = 0.10 * shake; freq = 3;);
    @VCALL squash(pt, heart | sx = 1.0 - 0.12 * shake; sy = 1.9 + 0.25 * shake;);
    @VCALL pose(pt, drop | size = girth;);
    ...
}
```

A limb of the tree is a rectangle, narrowed towards its end and stood on the
end of the limb below it:

```c
@SCALL rectangle_chaos(40, qcam, wood | scale_x = 1; scale_y = 1;){
    quibble_point_2D pt = _pt;
    @VCALL taper(pt | tip = slim;);
    @VCALL wobble(pt | amount = 0.04; freq = 6;);
    @VCALL stand(pt, joint | height = whole; width = mine.girth; lean = mine.lean;);
    ...
}
```

A leaf is a disk squeezed to a point at both ends (`pointed`), a petal is
the same with a wide top, a blade of grass is a tapered rectangle with a
curve (`sweep`).

One run of a poem draws many things: each thread picks one of them from its
index (`int who = _idx % 900;`), looks up where that one is, and plays the
chaos game for it. That is how 900 leaves, 96 blossoms, 260 raindrops and
every blade of grass in view are one poem each.

The shining of the little light is the only place with fractal flames. There
the moves are applied *before* `_pt = pt;`, so they feed back into the chaos
game. `ease` blends from "no move" to "the whole move", which lets a plain
disk open into a flame:

```c
@SCALL circle_chaos(160, qcam, c0 | location = heart; radius = 1;){
    quibble_point_2D pt = _pt;
    ... a few moves, picked at random ...
    @VCALL ease(pt, _pt | amount = dream;);
    @VCALL fold(pt, heart, qstate | folds = 5;);
    _pt = pt;
    @VCALL pose(pt, home | size = big; angle = tilt;);
    ...
}
```

Solid things (hill, tree, leaves, faces) go to a `prgba8888` canvas with
`histogram_output_prgba8888`, so their priorities decide what is in front.
Things made of light (rain, the little light, the flames, moon and stars) are
added up in a second buffer and tone mapped (`scribbles/glow.qbl`). The canvas
is twice the size of the picture and is averaged down at the end.

## Files

- `little_light.qbl`: the program; it only includes the scribbles.
- `scribbles/moves.qbl`: the verses.
- `scribbles/glow.qbl`: outputs that add light, tone mapping, the final
  picture.
- `scribbles/many.qbl`: per-thing random numbers and colours.
- `scribbles/weather.qbl`: hill, grass, flowers, clouds, rain, moon, stars.
- `scribbles/tree.qbl`: the tree, its leaves and blossoms, and who lives in
  it.
- `scribbles/creature.qbl`: the little light and its face.
- `scribbles/dreams.qbl`: how it shines.
- `little_light.c`: the director. For every frame it decides where
  everything is (`direct`) and runs the poems (`shoot`).
- `soundtrack.py`: the music and the rain, synthesised with numpy.
- `render.sh`, `Makefile`.

## Requirements

Linux with an OpenCL GPU. On Debian/Ubuntu:

```
sudo apt install git cmake clang gcc make opencl-headers ocl-icd-opencl-dev \
                 python3-numpy python3-scipy ffmpeg
```

Quibble, the version used here:

```
git clone https://github.com/leios/quibble.git && cd quibble
git checkout 08390bcf907367078e80b78a1ce2df9e2b4988fb
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..   # as your user: it copies the scribbles to ~/.config/quibble
make && sudo make install && sudo ldconfig
qbinfo                                # lists OpenCL platforms and devices
```

The film uses platform 0, device 0. If `qbinfo` shows your GPU somewhere
else, change `qb_configure_program(&qp, 0, 0)` in `little_light.c`.

## Render

```
./render.sh                                # everything -> little_light.mp4
./little_light still 50 frame.png          # one frame, at 50 seconds
```

The whole film takes about 20 minutes on a Quadro RTX 5000. It is rendered
in twelve pieces of five seconds (`pieces/`); delete a piece to have it
rendered again.
