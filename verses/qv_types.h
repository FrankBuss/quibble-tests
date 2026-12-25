#ifndef QV_TYPES_H
#define QV_TYPES_H

/* Shared between the C host (verses.c) and the GPU scribble (verses.qbl).
   Only floats inside, so the memory layout is identical on both sides. */

#define QV_NXF 6
#define QV_NVAR 14
#define QV_NPAL 6

typedef struct {
    float a, b, c, d, e, f;          /* affine: x' = a x + b y + c, y' = d x + e y + f */
    float weight, color, cspeed, pad0;
    float v[QV_NVAR];                /* variation weights */
} qv_xform;

typedef struct {
    qv_xform xf[QV_NXF];
    qv_xform fin;                    /* final transform (applied for plotting only) */
    float nxf, use_final, sym_a, sym_b;
    float sym_mix, mirror_a, mirror_b, total_weight;
    float cam_x, cam_y, cam_scale, cam_rot;
    float pal[QV_NPAL * 3];
    float pad1, pad2;
} qv_flame;

typedef struct {
    float kexp, bright, gamma, hot;
    float bloom, bloom_thresh, exposure, vignette;
    float grain, ca, fade, letterbox;
    float bg_r, bg_g, bg_b, time;
    float text_alpha, text_r, text_g, text_b;
    float text_k, flash, saturation, pad3;
} qv_post;

#endif
