#ifndef QV_FILM_H
#define QV_FILM_H

#include "engine.h"

#define FILM_FPS 30
#define FILM_SECONDS 60
#define FILM_FRAMES (FILM_FPS * FILM_SECONDS)
#define FILM_W 1920
#define FILM_H 1080

int film_num_palettes(void);
void film_palette(qv_flame *F, int index);
void film_random_flame(qv_flame *F, unsigned seed);
void film_rotate_xform(qv_xform *X, float angle);
void film_default_post(qv_post *P, const qv_engine *E);

int film_stills(const char *outdir, int W, int H, int n, const float *times);
int film_render(int first, int last, int W, int H);

#endif
