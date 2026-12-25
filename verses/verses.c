/*------------verses----------------------------------------------------------//
 Purpose: A one-minute film rendered with quibble.
   Modes:
     verses explore <first_seed> <count> <outdir>   random flames as thumbnails
     verses strip <outdir> <seed:xf>...              xform-rotation test strips
     verses stills <outdir> <w> <h> <t>...           frames of the film as PNG
     verses render [first] [last] [w h]              raw RGBA frames to stdout
//----------------------------------------------------------------------------*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "engine.h"
#include "film.h"

static int explore(unsigned first, int count, const char *outdir){
    qv_engine E;
    qv_engine_init(&E, "verses.qbl", 480, 270, 2, 65536, 200, 1);
    qv_post P;
    film_default_post(&P, &E);
    P.letterbox = 0;
    P.grain = 0;
    char fn[512];
    for (int i = 0; i < count; ++i){
        unsigned seed = first + i;
        qv_flame F;
        film_random_flame(&F, seed);
        float cx, cy, r;
        qv_estimate_frame(&F, &cx, &cy, &r, seed);
        F.cam_x = cx;
        F.cam_y = cy;
        F.cam_scale = 0.85f / (r > 1e-3f ? r : 1e-3f);
        qv_engine_frame(&E, &F, NULL, 0, 1, NULL, 0, 0, &P, i);
        snprintf(fn, sizeof(fn), "%s/seed_%05u.png", outdir, seed);
        qb_write_png_file(fn, E.qpix);
    }
    qv_engine_free(&E);
    return 0;
}

/* strip <outdir> <seed:xf>... : 8 frames per row, xform rotated 0..105 deg */
static int strip(int argc, char **argv){
    qv_engine E;
    qv_engine_init(&E, "verses.qbl", 480, 270, 2, 65536, 200, 1);
    qv_post P;
    film_default_post(&P, &E);
    P.grain = 0;
    char fn[512];
    for (int row = 3; row < argc; ++row){
        unsigned seed;
        int xf;
        sscanf(argv[row], "%u:%d", &seed, &xf);
        qv_flame F0;
        film_random_flame(&F0, seed);
        fprintf(stderr, "row %d: seed %u xf %d (nxf %d, sym %d)\n",
                row - 3, seed, xf, (int)F0.nxf, (int)F0.sym_a);
        float cx, cy, r;
        qv_estimate_frame(&F0, &cx, &cy, &r, seed);
        for (int col = 0; col < 8; ++col){
            qv_flame F = F0;
            film_rotate_xform(&F.xf[xf],
                              (float)col * 15.0f * (float)M_PI / 180.0f);
            F.cam_x = cx;
            F.cam_y = cy;
            F.cam_scale = 0.85f / (r > 1e-3f ? r : 1e-3f);
            qv_engine_frame(&E, &F, NULL, 0, 1, NULL, 0, 0, &P, col);
            snprintf(fn, sizeof(fn), "%s/r%03d_c%d.png", argv[2], row - 3, col);
            qb_write_png_file(fn, E.qpix);
        }
    }
    qv_engine_free(&E);
    return 0;
}

int main(int argc, char **argv){
    if (argc >= 4 && strcmp(argv[1], "strip") == 0){
        return strip(argc, argv);
    }
    if (argc >= 5 && strcmp(argv[1], "explore") == 0){
        return explore((unsigned)atoi(argv[2]), atoi(argv[3]), argv[4]);
    }
    if (argc >= 6 && strcmp(argv[1], "stills") == 0){
        int n = argc - 5;
        float *times = malloc(sizeof(float) * n);
        for (int i = 0; i < n; ++i){
            times[i] = (float)atof(argv[5 + i]);
        }
        int ret = film_stills(argv[2], atoi(argv[3]), atoi(argv[4]), n, times);
        free(times);
        return ret;
    }
    if (argc >= 2 && strcmp(argv[1], "render") == 0){
        int first = argc >= 3 ? atoi(argv[2]) : 0;
        int last = argc >= 4 ? atoi(argv[3]) : FILM_FRAMES - 1;
        int w = argc >= 5 ? atoi(argv[4]) : FILM_W;
        int h = argc >= 6 ? atoi(argv[5]) : FILM_H;
        return film_render(first, last, w, h);
    }
    fprintf(stderr,
            "usage:\n"
            "  verses explore <first_seed> <count> <outdir>\n"
            "  verses strip <outdir> <seed:xf>...\n"
            "  verses stills <outdir> <w> <h> <seconds>...\n"
            "  verses render [first_frame] [last_frame] [w h] > frames.rgba\n");
    return 1;
}
