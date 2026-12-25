#ifndef QV_ENGINE_H
#define QV_ENGINE_H

#include "quibble.h"
#include "qv_types.h"

#define QV_MAX_SUB 16
#define QV_MAX_PRIMS 512

typedef struct {
    int W, H, SS;
    int threads, iters, skip, subframes;
    quibble_program qp;
    quibble_pixels qpix;
    quibble_simple_camera acam, tcam;
    cl_mem acc, tacc, hdr, g0, g1, gs, gw, post_buf, prim_buf;
    cl_mem flame_buf[2 * QV_MAX_SUB];
} qv_engine;

/* text strokes: 8 floats per primitive (see stroke_chaos in verses.qbl) */
typedef struct {
    float p[QV_MAX_PRIMS * 8];
    int n;
    float len;
} qv_text;

void qv_engine_init(qv_engine *E, const char *qbl, int W, int H, int SS,
                    int threads, int iters, int subframes);
/* flames: one per motion-blur subframe, A and B are mixed by fmix;
   B may be NULL, text may be NULL */
void qv_engine_frame(qv_engine *E, qv_flame *fa, qv_flame *fb, float fmix,
                     int nflames,
                     qv_text *text, float text_thickness, int text_samples,
                     qv_post *post, int frame);
void qv_engine_free(qv_engine *E);

/* CPU mirror of the GPU transform, used for framing */
void qv_estimate_frame(const qv_flame *F, float *cx, float *cy, float *radius,
                       unsigned seed);
void qv_flame_finish(qv_flame *F);   /* recompute total_weight */

/* text */
void qv_text_clear(qv_text *T);
void qv_text_add(qv_text *T, const char *s, float cx, float cy, float xh,
                 float tracking);
float qv_text_width(const char *s, float xh, float tracking);

#endif
