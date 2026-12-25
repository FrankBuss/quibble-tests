/*------------film------------------------------------------------------------//
 Purpose: The timeline of "verses": scenes, camera moves, dissolves, titles
          and the colour grade, turned into qv_flame / qv_post per frame.
//----------------------------------------------------------------------------*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "film.h"

/*----------------------------------------------------------------------------//
    palettes
//----------------------------------------------------------------------------*/

enum { PAL_EMBER, PAL_ORCHID, PAL_LAGOON, PAL_NEBULA, PAL_AURORA, PAL_DUSK,
       PAL_PEARL, PAL_ICE, PAL_ROSE, PAL_GOLD, PAL_VIOLET };

static const float palettes[][QV_NPAL * 3] = {
    /* ember */
    {0.06f,0.01f,0.00f, 0.50f,0.08f,0.02f, 0.95f,0.35f,0.05f, 1.00f,0.62f,0.18f, 1.00f,0.84f,0.52f, 1.00f,0.97f,0.90f},
    /* orchid */
    {0.18f,0.02f,0.30f, 0.55f,0.05f,0.48f, 0.95f,0.20f,0.50f, 1.00f,0.45f,0.35f, 1.00f,0.75f,0.35f, 1.00f,0.95f,0.80f},
    /* lagoon */
    {0.00f,0.08f,0.14f, 0.00f,0.30f,0.42f, 0.00f,0.60f,0.66f, 0.30f,0.85f,0.80f, 0.70f,0.95f,0.95f, 1.00f,1.00f,1.00f},
    /* nebula */
    {0.06f,0.02f,0.22f, 0.20f,0.05f,0.60f, 0.45f,0.20f,0.95f, 0.70f,0.50f,1.00f, 0.95f,0.80f,1.00f, 1.00f,1.00f,1.00f},
    /* aurora */
    {0.00f,0.10f,0.16f, 0.00f,0.45f,0.40f, 0.20f,0.80f,0.45f, 0.70f,0.95f,0.50f, 0.95f,0.90f,0.60f, 1.00f,0.95f,0.85f},
    /* dusk */
    {0.05f,0.10f,0.35f, 0.15f,0.35f,0.80f, 0.60f,0.60f,0.90f, 1.00f,0.60f,0.40f, 1.00f,0.40f,0.20f, 1.00f,0.85f,0.60f},
    /* pearl: the ring */
    {1.00f,0.98f,0.95f, 0.85f,0.90f,1.00f, 0.62f,0.70f,1.00f, 0.58f,0.52f,0.92f, 0.72f,0.48f,0.78f, 0.95f,0.60f,0.55f},
    /* ice: I drift */
    {0.02f,0.10f,0.22f, 0.05f,0.30f,0.55f, 0.20f,0.60f,0.85f, 0.55f,0.85f,0.98f, 0.85f,0.96f,1.00f, 1.00f,1.00f,1.00f},
    /* rose: II bloom */
    {0.30f,0.02f,0.18f, 0.75f,0.10f,0.35f, 1.00f,0.35f,0.45f, 1.00f,0.60f,0.45f, 1.00f,0.82f,0.55f, 1.00f,0.96f,0.85f},
    /* gold: III flow */
    {0.20f,0.05f,0.01f, 0.70f,0.25f,0.04f, 1.00f,0.55f,0.12f, 1.00f,0.75f,0.35f, 1.00f,0.90f,0.65f, 1.00f,0.98f,0.92f},
    /* violet: IV orbit */
    {0.10f,0.03f,0.35f, 0.30f,0.10f,0.80f, 0.50f,0.35f,1.00f, 0.40f,0.65f,1.00f, 0.80f,0.85f,1.00f, 1.00f,0.95f,1.00f},
};

int film_num_palettes(void){
    return 6;   /* the explorer only draws from the first six */
}

void film_palette(qv_flame *F, int index){
    memcpy(F->pal, palettes[index], sizeof(F->pal));
}

/*----------------------------------------------------------------------------//
    random genomes
//----------------------------------------------------------------------------*/

static unsigned rs;
static float frand(void){
    rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5;
    return (float)(rs >> 8) / 16777216.0f;
}

void film_random_flame(qv_flame *F, unsigned seed){
    static const int good_vars[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13};
    static const int syms[] = {1, 1, 1, 2, 3, 4, 5, 6, 7, 8};
    rs = seed * 747796405u + 2891336453u;
    if (rs == 0) rs = 1;
    for (int i = 0; i < 4; ++i) frand();

    memset(F, 0, sizeof(*F));
    int n = 2 + (int)(frand() * 3);
    F->nxf = (float)n;
    for (int i = 0; i < n; ++i){
        qv_xform *X = &F->xf[i];
        X->a = frand() * 2 - 1; X->b = frand() * 2 - 1; X->c = frand() * 2 - 1;
        X->d = frand() * 2 - 1; X->e = frand() * 2 - 1; X->f = frand() * 2 - 1;
        X->weight = 0.25f + frand();
        X->color = (float)i / (float)(n - 1);
        X->cspeed = 0.5f;
        int nv = 1 + (frand() < 0.5f);
        for (int j = 0; j < nv; ++j){
            int v = good_vars[(int)(frand() * 13)];
            X->v[v] += 0.4f + frand() * 0.6f;
        }
    }
    F->sym_a = F->sym_b = (float)syms[(int)(frand() * 10)];
    F->mirror_a = F->mirror_b = frand() < 0.3f;
    film_palette(F, (int)(frand() * film_num_palettes()));
}

void film_rotate_xform(qv_xform *X, float ang){
    float c = cosf(ang), s = sinf(ang);
    float a = c * X->a - s * X->d, b = c * X->b - s * X->e;
    float d = s * X->a + c * X->d, e = s * X->b + c * X->e;
    X->a = a; X->b = b; X->d = d; X->e = e;
}

void film_default_post(qv_post *P, const qv_engine *E){
    memset(P, 0, sizeof(*P));
    double pts = (double)E->threads * (E->iters - E->skip) * E->subframes;
    P->kexp = (float)(1.5 * (double)E->W * E->H / pts);
    P->bright = 1.0f;
    P->gamma = 2.5f;
    P->hot = 0.45f;
    P->bloom = 0.7f;
    P->bloom_thresh = 0.3f;
    P->exposure = 1.25f;
    P->vignette = 0.55f;
    P->grain = 0.022f;
    P->ca = 0.0012f;
    P->fade = 1.0f;
    P->saturation = 1.08f;
    P->letterbox = 0.128f;          /* 2.39 : 1 */
    P->text_k = 0.004f;
    P->text_r = 1.0f; P->text_g = 0.95f; P->text_b = 0.88f;
}

/*----------------------------------------------------------------------------//
    easing
//----------------------------------------------------------------------------*/

static float clamp01(float x){ return x < 0 ? 0 : (x > 1 ? 1 : x); }
static float smooth(float x){ x = clamp01(x); return x * x * (3 - 2 * x); }
static float lerpf(float a, float b, float t){ return a + (b - a) * t; }
static float ease_out_expo(float x){
    x = clamp01(x);
    return x >= 1 ? 1 : 1 - powf(2, -10 * x);
}
/* 0 -> 1 -> 0 envelope: fade in over [a, b], out over [c, d] */
static float envelope(float t, float a, float b, float c, float d){
    if (t <= a || t >= d) return 0;
    if (t < b) return smooth((t - a) / (b - a));
    if (t > c) return 1 - smooth((t - c) / (d - c));
    return 1;
}

/*----------------------------------------------------------------------------//
    scenes
//----------------------------------------------------------------------------*/

typedef struct {
    const char *label;
    unsigned seed;            /* 0: the ring */
    int palette;
    float start, end;         /* nominal; dissolves straddle the boundaries */
    float h_out;              /* half width of the dissolve into the next one */
    float rot[QV_NXF];        /* xform rotation, rad/s */
    float cam_rot0, cam_rot_rate;
    float zoom0, zoom1;
    float fill;               /* attractor radius as a fraction of half height */
    float bright;
    float bg[3];
    /* computed */
    qv_flame base;
    float cx, cy, radius, h_in;
} scene_t;

#define T_RING_END 55.0f
#define COLLAPSE_START 52.3f

static scene_t scenes[] = {
    { NULL,        0,   PAL_PEARL,  0.0f,  6.5f, 1.2f, {0},
      0, 0, 1, 1, 0.42f, 1.0f, {0.010f, 0.012f, 0.022f} },
    { "I   drift", 123, PAL_ICE,    6.5f, 17.5f, 1.0f, {0, -0.06f, 0.13f},
      0.4f, 0.035f, 0.92f, 1.08f, 0.66f, 0.8f, {0.000f, 0.018f, 0.040f} },
    { "II   bloom", 124, PAL_ROSE, 17.5f, 29.5f, 1.0f, {0, 0, 0.15f},
      0.0f, -0.03f, 0.95f, 1.12f, 0.74f, 0.75f, {0.040f, 0.006f, 0.022f} },
    { "III   flow", 59, PAL_GOLD,  29.5f, 41.0f, 1.0f, {0, 0.11f, -0.17f},
      -0.3f, 0.06f, 0.95f, 1.22f, 1.10f, 1.0f, {0.030f, 0.014f, 0.000f} },
    { "IV   orbit", 98, PAL_VIOLET, 41.0f, T_RING_END, 0.12f, {0, 0.13f},
      0.0f, 0.12f, 0.95f, 1.10f, 0.85f, 1.0f, {0.016f, 0.004f, 0.045f} },
    { NULL,        0,   PAL_PEARL, T_RING_END, 60.0f, 0.0f, {0},
      0, 0, 1, 1, 0.42f, 1.0f, {0.010f, 0.012f, 0.022f} },
};
#define NSCENES ((int)(sizeof(scenes) / sizeof(scenes[0])))

static void ring_flame(qv_flame *F, float t, float radius){
    memset(F, 0, sizeof(*F));
    F->nxf = 2;
    F->sym_a = F->sym_b = 1;
    /* xf0: a perfect circle */
    F->xf[0].weight = 1.0f;
    F->xf[0].v[12] = 1.0f;
    F->xf[0].color = 0.0f;
    F->xf[0].cspeed = 1.0f;
    /* xf1: echoes, each one a little larger and dimmer */
    float k = 1.16f + 0.03f * sinf(2.0f * (float)M_PI * t / 3.2f);
    F->xf[1].weight = 0.13f;
    F->xf[1].a = k; F->xf[1].e = k;
    F->xf[1].v[0] = 1.0f;
    F->xf[1].color = 1.0f;
    F->xf[1].cspeed = 0.45f;
    film_palette(F, PAL_PEARL);
    F->cam_scale = radius;
}

static void scene_setup(void){
    for (int i = 0; i < NSCENES; ++i){
        scene_t *S = &scenes[i];
        S->h_in = (i > 0) ? scenes[i - 1].h_out : 0.0f;
        if (S->seed == 0){
            continue;
        }
        film_random_flame(&S->base, S->seed);
        film_palette(&S->base, S->palette);

        /* frame the attractor over the whole scene, not just its first pose */
        float dur = (S->end + S->h_out) - (S->start - S->h_in);
        float sx = 0, sy = 0, sr = 0;
        for (int j = 0; j < 5; ++j){
            qv_flame F = S->base;
            float tau = dur * (float)j / 4.0f;
            for (int x = 0; x < QV_NXF; ++x){
                film_rotate_xform(&F.xf[x], S->rot[x] * tau);
            }
            float cx, cy, r;
            qv_estimate_frame(&F, &cx, &cy, &r, 7);
            sx += cx; sy += cy; sr += r;
        }
        S->cx = sx / 5; S->cy = sy / 5; S->radius = sr / 5;
        fprintf(stderr, "scene %d seed %u: centre (%.3f, %.3f) radius %.3f\n",
                i, S->seed, S->cx, S->cy, S->radius);
    }
}

/* one scene at absolute time t, `dissolve` in [-1, 1]:
   < 0 while fading in (B side), > 0 while fading out (A side) */
static void scene_eval(int idx, float t, float dissolve, qv_flame *F){
    scene_t *S = &scenes[idx];
    float vis_start = S->start - S->h_in;
    float tau = t - vis_start;

    if (S->seed == 0){
        float radius;
        if (idx == 0){
            radius = S->fill * ease_out_expo((t - 0.3f) / 2.6f);
        }
        else {
            radius = S->fill * ease_out_expo((t - T_RING_END) / 1.8f);
        }
        ring_flame(F, t, fmaxf(radius, 1e-4f));
    }
    else {
        *F = S->base;
        for (int x = 0; x < QV_NXF; ++x){
            film_rotate_xform(&F->xf[x], S->rot[x] * tau);
        }
        float u = clamp01((t - S->start) / (S->end - S->start));
        float zoom = lerpf(S->zoom0, S->zoom1, smooth(u));
        F->cam_x = S->cx;
        F->cam_y = S->cy;
        F->cam_scale = S->fill / S->radius * zoom;
        F->cam_rot = S->cam_rot0 + S->cam_rot_rate * tau;

        if (idx == NSCENES - 2 && t > COLLAPSE_START){
            /* coda: the orbit spins up and falls into a single point */
            float c = clamp01((t - COLLAPSE_START) / (T_RING_END - COLLAPSE_START));
            float c3 = c * c * c;
            F->cam_scale *= fmaxf(1.0f - c3, 0.002f);
            F->cam_rot += 5.0f * c3;
        }
    }

    if (dissolve > 0){
        F->cam_scale *= 1.0f + 0.35f * dissolve * dissolve;
    }
    else if (dissolve < 0){
        F->cam_scale *= lerpf(0.8f, 1.0f, 1.0f + dissolve);
    }
}

/* which scenes are on screen at t, and how far the dissolve is */
static void scene_pick(float t, int *a, int *b, float *s){
    for (int i = 0; i < NSCENES - 1; ++i){
        float bnd = scenes[i].end;
        float h = scenes[i].h_out;
        if (h > 0 && t >= bnd - h && t <= bnd + h){
            *a = i;
            *b = i + 1;
            *s = smooth((t - (bnd - h)) / (2 * h));
            return;
        }
    }
    for (int i = 0; i < NSCENES; ++i){
        if (t < scenes[i].end || i == NSCENES - 1){
            *a = i;
            *b = -1;
            *s = 0;
            return;
        }
    }
}

/*----------------------------------------------------------------------------//
    one frame
//----------------------------------------------------------------------------*/

static void text_left(qv_text *T, const char *s, float x, float y, float xh,
                      float tracking){
    float w = qv_text_width(s, xh, tracking);
    qv_text_add(T, s, x + w / 2, y, xh, tracking);
}

static void film_frame(qv_engine *E, float t, int frame){
    static qv_flame fa[QV_MAX_SUB], fb[QV_MAX_SUB];
    static qv_text text;
    int a, b;
    float s;
    scene_pick(t, &a, &b, &s);

    /* motion blur: subframes spread over a 180 degree shutter */
    int K = E->subframes;
    for (int k = 0; k < K; ++k){
        float tk = t + (((float)k + 0.5f) / (float)K - 0.5f) * 0.5f / FILM_FPS;
        int ak, bk;
        float sk;
        scene_pick(tk, &ak, &bk, &sk);
        if (bk < 0){
            scene_eval(ak, tk, 0, &fa[k]);
            fb[k] = fa[k];
        }
        else {
            scene_eval(ak, tk, sk, &fa[k]);
            scene_eval(bk, tk, -(1.0f - sk), &fb[k]);
        }
    }
    float fmix = (b < 0) ? 0.0f : s;

    qv_post P;
    film_default_post(&P, E);
    P.time = t;
    const float *bga = scenes[a].bg;
    const float *bgb = (b < 0) ? bga : scenes[b].bg;
    P.bg_r = lerpf(bga[0], bgb[0], fmix);
    P.bg_g = lerpf(bga[1], bgb[1], fmix);
    P.bg_b = lerpf(bga[2], bgb[2], fmix);
    P.bright *= lerpf(scenes[a].bright, (b < 0) ? scenes[a].bright : scenes[b].bright, fmix);

    /* fade from / to black, and the flash when the orbit collapses */
    P.fade = smooth(t / 1.0f) * (1.0f - smooth((t - 58.4f) / 1.5f));
    if (t > T_RING_END){
        P.flash = 0.30f * expf(-(t - T_RING_END) / 0.09f);
        P.bloom += 1.2f * expf(-(t - T_RING_END) / 0.5f);
    }

    /* titles */
    qv_text_clear(&text);
    float thick = 0.0024f;
    if (t < 6.5f){
        qv_text_add(&text, "verses", 0.0f, 0.0f, 0.075f, 0.5f);
        P.text_alpha = envelope(t, 1.6f, 2.6f, 4.6f, 5.6f);
    }
    else if (t > T_RING_END){
        qv_text_add(&text, "made with quibble", 0.0f, 0.0f, 0.03f, 0.45f);
        P.text_alpha = envelope(t, 56.0f, 57.0f, 60.5f, 61.0f);
        thick = 0.0018f;
    }
    else {
        for (int i = 1; i < NSCENES - 1; ++i){
            float t0 = scenes[i].start + 0.9f;
            if (t > t0 && t < t0 + 4.5f){
                text_left(&text, scenes[i].label, -1.55f, -0.60f, 0.032f, 0.6f);
                P.text_alpha = 0.85f * envelope(t, t0, t0 + 0.7f, t0 + 3.3f, t0 + 4.3f);
                thick = 0.0017f;
            }
        }
    }
    int samples = (int)(text.len * 2.0e6f);

    qv_engine_frame(E, fa, fb, fmix, K, text.n > 0 ? &text : NULL, thick,
                    samples, &P, frame);
}

static void film_engine(qv_engine *E, int W, int H, int full){
    scene_setup();
    if (full){
        qv_engine_init(E, "verses.qbl", W, H, 2, 131072, 320, 6);
    }
    else {
        qv_engine_init(E, "verses.qbl", W, H, 2, 65536, 240, 4);
    }
}

int film_stills(const char *outdir, int W, int H, int n, const float *times){
    qv_engine E;
    film_engine(&E, W, H, W >= 1920);
    char fn[512];
    for (int i = 0; i < n; ++i){
        film_frame(&E, times[i], (int)(times[i] * FILM_FPS));
        snprintf(fn, sizeof(fn), "%s/t%06.2f.png", outdir, times[i]);
        qb_write_png_file(fn, E.qpix);
    }
    qv_engine_free(&E);
    return 0;
}

int film_render(int first, int last, int W, int H){
    qv_engine E;
    film_engine(&E, W, H, W >= 1920);
    size_t frame_bytes = (size_t)W * H * 4;
    for (int f = first; f <= last; ++f){
        film_frame(&E, (float)f / FILM_FPS, f);
        fwrite(E.qpix.host_data, 1, frame_bytes, stdout);
        if (f % 150 == 0){
            fprintf(stderr, "frame %d / %d\n", f, last);
        }
    }
    fflush(stdout);
    qv_engine_free(&E);
    return 0;
}
