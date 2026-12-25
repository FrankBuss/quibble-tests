/*------------engine----------------------------------------------------------//
 Purpose: Host side of "verses": owns the quibble program, the GPU buffers
          and runs the poems for one frame. Also holds the stroke font.
//----------------------------------------------------------------------------*/

#include <limits.h>
#include "engine.h"

static cl_mem mkbuf(qv_engine *E, size_t size){
    cl_int err;
    cl_mem m = clCreateBuffer(E->qp.context, CL_MEM_READ_WRITE, size, NULL,
                              &err);
    cl_check(err);
    return m;
}

static void upload(qv_engine *E, cl_mem m, const void *data, size_t size){
    cl_check(clEnqueueWriteBuffer(E->qp.command_queue, m, CL_TRUE, 0, size,
                                  data, 0, NULL, NULL));
}

static void zero(qv_engine *E, cl_mem m, size_t size){
    cl_uint z = 0;
    cl_check(clEnqueueFillBuffer(E->qp.command_queue, m, &z, sizeof(z), 0,
                                 size, 0, NULL, NULL));
}

static size_t round_up(size_t n, size_t m){
    return ((n + m - 1) / m) * m;
}

void qv_engine_init(qv_engine *E, const char *qbl, int W, int H, int SS,
                    int threads, int iters, int subframes){
    memset(E, 0, sizeof(*E));
    E->W = W;
    E->H = H;
    E->SS = SS;
    E->threads = threads;
    E->iters = iters;
    E->skip = 24;
    E->subframes = subframes;

    char full[PATH_MAX];
    if (realpath(qbl, full) == NULL){
        fprintf(stderr, "cannot find %s\n", qbl);
        exit(1);
    }
    E->qp = qb_parse_program_file(full);
    qb_configure_program(&E->qp, 0, 0);

    /* world: y in [-1, 1], x in [-W/H, W/H]; quibble cameras are centred */
    float wx = 2.0f * (float)W / (float)H;
    E->acam = qb_create_simple_camera((float)(H * SS) / 2.0f, wx, 2.0f,
                                      0.0f, 0.0f);
    E->tcam = qb_create_simple_camera((float)H / 2.0f, wx, 2.0f,
                                      0.0f, 0.0f);
    if (qb_find_camera_width(E->acam) != W * SS ||
        qb_find_camera_height(E->acam) != H * SS ||
        qb_find_camera_width(E->tcam) != W ||
        qb_find_camera_height(E->tcam) != H){
        fprintf(stderr, "camera / buffer size mismatch\n");
        exit(1);
    }

    E->qpix = qb_create_pixel_array(E->qp, W, H, RGBA8888);

    size_t npix = (size_t)W * H;
    size_t nlow = (size_t)(W / 4) * (H / 4);
    E->acc = mkbuf(E, npix * SS * SS * 4 * sizeof(cl_uint));
    E->tacc = mkbuf(E, npix * sizeof(cl_uint));
    E->hdr = mkbuf(E, npix * 3 * sizeof(float));
    E->g0 = mkbuf(E, nlow * 3 * sizeof(float));
    E->g1 = mkbuf(E, nlow * 3 * sizeof(float));
    E->gs = mkbuf(E, nlow * 3 * sizeof(float));
    E->gw = mkbuf(E, nlow * 3 * sizeof(float));
    E->post_buf = mkbuf(E, sizeof(qv_post));
    E->prim_buf = mkbuf(E, sizeof(float) * QV_MAX_PRIMS * 8);
    for (int i = 0; i < 2 * QV_MAX_SUB; ++i){
        E->flame_buf[i] = mkbuf(E, sizeof(qv_flame));
    }

    /* arguments that never change */
    qb_set_args(&E->qp, "flame_shader", 4,
                "__global uint *acc", &E->acc,
                "quibble_simple_camera acam", &E->acam,
                "int num_iterations", &E->iters,
                "int num_skip", &E->skip);

    qb_set_args(&E->qp, "glyph_shader", 3,
                "__global uint *tacc", &E->tacc,
                "quibble_simple_camera tcam", &E->tcam,
                "__global const float *prims", &E->prim_buf);

    qb_set_args(&E->qp, "tonemap", 7,
                "__global uint *acc", &E->acc,
                "__global uint *tacc", &E->tacc,
                "__global float *hdr", &E->hdr,
                "__global const qv_post *P", &E->post_buf,
                "int out_w", &E->W,
                "int out_h", &E->H,
                "int ss", &E->SS);

    qb_set_args(&E->qp, "bloom_down", 5,
                "__global float *hdr", &E->hdr,
                "__global float *gsrc", &E->g0,
                "__global const qv_post *P", &E->post_buf,
                "int out_w", &E->W,
                "int out_h", &E->H);

    qb_set_args(&E->qp, "composite", 5,
                "__global float *hdr", &E->hdr,
                "__global float *glow_s", &E->gs,
                "__global float *glow_w", &E->gw,
                "quibble_pixels_rgba8888 qps", E->qpix,
                "__global const qv_post *P", &E->post_buf);
}

static void blur(qv_engine *E, cl_mem src, cl_mem dst, int horizontal,
                 float sigma){
    int bw = E->W / 4;
    int bh = E->H / 4;
    qb_set_args(&E->qp, "bloom_blur", 6,
                "__global float *bsrc", &src,
                "__global float *bdst", &dst,
                "int bw", &bw,
                "int bh", &bh,
                "int horizontal", &horizontal,
                "float sigma", &sigma);
    qb_run(E->qp, "bloom_blur", round_up((size_t)bw * bh, 256), 256);
}

void qv_engine_frame(qv_engine *E, qv_flame *fa, qv_flame *fb, float fmix,
                     int nflames,
                     qv_text *text, float text_thickness, int text_samples,
                     qv_post *post, int frame){
    size_t npix = (size_t)E->W * E->H;
    zero(E, E->acc, npix * E->SS * E->SS * 4 * sizeof(cl_uint));
    zero(E, E->tacc, npix * sizeof(cl_uint));

    if (nflames > QV_MAX_SUB){
        nflames = QV_MAX_SUB;
    }
    if (fb == NULL){
        fb = fa;
        fmix = 0.0f;
    }
    for (int k = 0; k < nflames; ++k){
        qv_flame_finish(&fa[k]);
        qv_flame_finish(&fb[k]);
        upload(E, E->flame_buf[2 * k], &fa[k], sizeof(qv_flame));
        upload(E, E->flame_buf[2 * k + 1], &fb[k], sizeof(qv_flame));
        int seed = frame * QV_MAX_SUB + k;
        qb_set_args(&E->qp, "flame_shader", 4,
                    "__global const qv_flame *FA", &E->flame_buf[2 * k],
                    "__global const qv_flame *FB", &E->flame_buf[2 * k + 1],
                    "float fmix", &fmix,
                    "int seed", &seed);
        qb_run(E->qp, "flame_shader", (size_t)E->threads, 256);
    }

    if (text != NULL && text->n > 0){
        upload(E, E->prim_buf, text->p, sizeof(float) * 8 * text->n);
        int seed = frame;
        int samples = 64;
        size_t nthreads = round_up((size_t)(text_samples / samples) + 1, 256);
        qb_set_args(&E->qp, "glyph_shader", 4,
                    "int nprims", &text->n,
                    "float thickness", &text_thickness,
                    "int num_samples", &samples,
                    "int seed", &seed);
        qb_run(E->qp, "glyph_shader", nthreads, 256);
    }

    upload(E, E->post_buf, post, sizeof(qv_post));
    qb_run(E->qp, "tonemap", round_up(npix, 256), 256);
    qb_run(E->qp, "bloom_down",
           round_up((size_t)(E->W / 4) * (E->H / 4), 256), 256);
    blur(E, E->g0, E->g1, 1, 2.5f);
    blur(E, E->g1, E->gs, 0, 2.5f);
    blur(E, E->gs, E->g1, 1, 9.0f);
    blur(E, E->g1, E->gw, 0, 9.0f);

    qb_set_args(&E->qp, "composite", 1, "int frame", &frame);
    qb_run(E->qp, "composite", round_up(npix, 256), 256);

    qb_pixels_device_to_host(E->qpix);
}

void qv_engine_free(qv_engine *E){
    clReleaseMemObject(E->acc);
    clReleaseMemObject(E->tacc);
    clReleaseMemObject(E->hdr);
    clReleaseMemObject(E->g0);
    clReleaseMemObject(E->g1);
    clReleaseMemObject(E->gs);
    clReleaseMemObject(E->gw);
    clReleaseMemObject(E->post_buf);
    clReleaseMemObject(E->prim_buf);
    for (int i = 0; i < 2 * QV_MAX_SUB; ++i){
        clReleaseMemObject(E->flame_buf[i]);
    }
    qb_free_pixels(E->qpix);
    qb_free_program(E->qp);
}

/*----------------------------------------------------------------------------//
    CPU mirror of qv_apply (for framing the camera)
//----------------------------------------------------------------------------*/

static unsigned rng_next(unsigned *s){
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

static float rng_float(unsigned *s){
    return (float)(rng_next(s) >> 8) / 16777216.0f;
}

static void cpu_apply(const qv_xform *X, float *px, float *py, unsigned *s){
    float x = X->a * *px + X->b * *py + X->c;
    float y = X->d * *px + X->e * *py + X->f;
    float r2 = x * x + y * y;
    float r = sqrtf(r2);
    float th = atan2f(y, x);
    float ox = 0, oy = 0, w;
    const float PI = (float)M_PI;

    w = X->v[0];  if (w != 0){ ox += w * x; oy += w * y; }
    w = X->v[1];  if (w != 0){ ox += w * sinf(x); oy += w * sinf(y); }
    w = X->v[2];  if (w != 0){ float ir = 1.0f / (r2 + 1e-6f); ox += w * x * ir; oy += w * y * ir; }
    w = X->v[3];  if (w != 0){ float sr = sinf(r2), cr = cosf(r2); ox += w * (x * sr - y * cr); oy += w * (x * cr + y * sr); }
    w = X->v[4];  if (w != 0){ float ir = 1.0f / (r + 1e-6f); ox += w * (x - y) * (x + y) * ir; oy += w * 2 * x * y * ir; }
    w = X->v[5];  if (w != 0){ ox += w * th / PI; oy += w * (r - 1); }
    w = X->v[6];  if (w != 0){ ox += w * r * sinf(th + r); oy += w * r * cosf(th - r); }
    w = X->v[7];  if (w != 0){ ox += w * r * sinf(th * r); oy -= w * r * cosf(th * r); }
    w = X->v[8];  if (w != 0){ float t = th / PI; ox += w * t * sinf(PI * r); oy += w * t * cosf(PI * r); }
    w = X->v[9];  if (w != 0){ float ir = 1.0f / (r + 1e-6f); ox += w * (cosf(th) + sinf(r)) * ir; oy += w * (sinf(th) - cosf(r)) * ir; }
    w = X->v[10]; if (w != 0){ float sq = sqrtf(r); float om = (rng_next(s) & 1) ? PI : 0; ox += w * sq * cosf(th * 0.5f + om); oy += w * sq * sinf(th * 0.5f + om); }
    w = X->v[11]; if (w != 0){ float k = 4.0f / (r2 + 4.0f); ox += w * k * x; oy += w * k * y; }
    w = X->v[12]; if (w != 0){ float a = rng_float(s) * 2 * PI; ox += w * cosf(a); oy += w * sinf(a); }
    w = X->v[13]; if (w != 0){ ox += w * sinf(x); oy += w * y; }
    *px = ox;
    *py = oy;
}

void qv_flame_finish(qv_flame *F){
    float t = 0;
    for (int i = 0; i < (int)F->nxf; ++i){
        t += F->xf[i].weight;
    }
    F->total_weight = t;
}

static int cmp_float(const void *a, const void *b){
    float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

/* Robust centre (median) and radius (92nd percentile) of the attractor,
   in flame space (after the final transform, before the camera). */
void qv_estimate_frame(const qv_flame *F, float *cx, float *cy, float *radius,
                       unsigned seed){
    enum { N = 20000 };
    static float xs[N], ys[N], ds[N];
    qv_flame G = *F;
    qv_flame_finish(&G);
    unsigned s = seed * 2654435761u + 12345u;
    if (s == 0) s = 1;
    float x = rng_float(&s) * 2 - 1, y = rng_float(&s) * 2 - 1;
    int n = 0, it = 0;
    int nxf = (int)G.nxf;
    while (n < N && it < N * 4){
        ++it;
        float pick = rng_float(&s) * G.total_weight;
        int k = 0;
        float acc = G.xf[0].weight;
        while (pick > acc && k < nxf - 1){ k++; acc += G.xf[k].weight; }
        cpu_apply(&G.xf[k], &x, &y, &s);
        int sym = (int)G.sym_a;
        if (sym > 1){
            float a = 2 * (float)M_PI * (float)(rng_next(&s) % sym) / sym;
            float nx = x * cosf(a) - y * sinf(a);
            y = x * sinf(a) + y * cosf(a);
            x = nx;
        }
        if (!(fabsf(x) < 1e4f && fabsf(y) < 1e4f)){
            x = rng_float(&s) * 2 - 1; y = rng_float(&s) * 2 - 1;
            continue;
        }
        if (it < 30) continue;
        float px = x, py = y;
        if (G.use_final > 0.5f) cpu_apply(&G.fin, &px, &py, &s);
        if (!(fabsf(px) < 1e4f && fabsf(py) < 1e4f)) continue;
        xs[n] = px; ys[n] = py; ++n;
    }
    if (n < 100){ *cx = 0; *cy = 0; *radius = 1; return; }
    memcpy(ds, xs, sizeof(float) * n); qsort(ds, n, sizeof(float), cmp_float);
    float mx = ds[n / 2];
    memcpy(ds, ys, sizeof(float) * n); qsort(ds, n, sizeof(float), cmp_float);
    float my = ds[n / 2];
    for (int i = 0; i < n; ++i){
        ds[i] = sqrtf((xs[i] - mx) * (xs[i] - mx) + (ys[i] - my) * (ys[i] - my));
    }
    qsort(ds, n, sizeof(float), cmp_float);
    *cx = mx;
    *cy = my;
    *radius = ds[(int)(n * 0.92f)];
}

/*----------------------------------------------------------------------------//
    stroke font: geometric lowercase, x-height = 1, baseline y = 0
//----------------------------------------------------------------------------*/

typedef struct { float w; } glyph_info;

static qv_text *cur_T;
static float cur_x, cur_y, cur_s;

static void push_prim(int type, float a, float b, float c, float d, float e){
    if (cur_T->n >= QV_MAX_PRIMS) return;
    float *p = &cur_T->p[8 * cur_T->n];
    float len;
    p[0] = (float)type;
    if (type == 0){
        p[1] = cur_x + a * cur_s; p[2] = cur_y + b * cur_s;
        p[3] = cur_x + c * cur_s; p[4] = cur_y + d * cur_s;
        p[5] = 0;
        len = hypotf(p[3] - p[1], p[4] - p[2]);
    }
    else {
        p[1] = cur_x + a * cur_s; p[2] = cur_y + b * cur_s;
        p[3] = c * cur_s;
        p[4] = d * (float)M_PI / 180.0f; p[5] = e * (float)M_PI / 180.0f;
        len = fabsf(p[5] - p[4]) * p[3];
    }
    p[6] = 0;
    cur_T->len += len;
    p[7] = cur_T->len;
    cur_T->n++;
}

#define L(a, b, c, d) push_prim(0, a, b, c, d, 0)
#define A(cx, cy, r, a0, a1) push_prim(1, cx, cy, r, a0, a1)

/* draws glyph at (cur_x, cur_y) if draw != 0, returns advance width */
static float glyph(char ch, int draw){
    switch (ch){
    case 'a': if (draw){ A(.5f, .5f, .5f, 0, 360); L(1, 0, 1, 1); } return 1.0f;
    case 'b': if (draw){ L(0, 0, 0, 1.55f); A(.5f, .5f, .5f, 0, 360); } return 1.0f;
    case 'd': if (draw){ A(.5f, .5f, .5f, 0, 360); L(1, 0, 1, 1.55f); } return 1.0f;
    case 'e': if (draw){ L(0, .5f, 1, .5f); A(.5f, .5f, .5f, 0, 318); } return 1.0f;
    case 'f': if (draw){ L(.3f, 0, .3f, 1.25f); A(.6f, 1.25f, .3f, 180, 40); L(0, 1, .65f, 1); } return 0.75f;
    case 'h': if (draw){ L(0, 0, 0, 1.55f); A(.45f, .55f, .45f, 180, 0); L(.9f, 0, .9f, .55f); } return 0.9f;
    case 'i': if (draw){ L(0, 0, 0, 1); A(0, 1.36f, .035f, 0, 360); } return 0.0f;
    case 'l': if (draw){ L(0, 0, 0, 1.55f); } return 0.0f;
    case 'm': if (draw){ L(0, 0, 0, 1); A(.35f, .65f, .35f, 180, 0); L(.7f, 0, .7f, .65f);
                         A(1.05f, .65f, .35f, 180, 0); L(1.4f, 0, 1.4f, .65f); } return 1.4f;
    case 'n': if (draw){ L(0, 0, 0, 1); A(.45f, .55f, .45f, 180, 0); L(.9f, 0, .9f, .55f); } return 0.9f;
    case 'o': if (draw){ A(.5f, .5f, .5f, 0, 360); } return 1.0f;
    case 'q': if (draw){ A(.5f, .5f, .5f, 0, 360); L(1, 1, 1, -.55f); } return 1.0f;
    case 'r': if (draw){ L(0, 0, 0, 1); A(.5f, .5f, .5f, 180, 72); } return 0.66f;
    case 's': if (draw){ A(.3f, .75f, .25f, 20, 270); A(.3f, .25f, .25f, 90, -160); } return 0.56f;
    case 't': if (draw){ L(.25f, 0, .25f, 1.35f); L(0, 1, .6f, 1); } return 0.6f;
    case 'u': if (draw){ L(0, 1, 0, .45f); A(.45f, .45f, .45f, 180, 360); L(.9f, 1, .9f, 0); } return 0.9f;
    case 'v': if (draw){ L(0, 1, .45f, 0); L(.45f, 0, .9f, 1); } return 0.9f;
    case 'w': if (draw){ L(0, 1, .32f, 0); L(.32f, 0, .64f, .8f); L(.64f, .8f, .96f, 0); L(.96f, 0, 1.28f, 1); } return 1.28f;
    case 'I': if (draw){ L(0, 0, 0, 1.4f); } return 0.0f;
    case 'V': if (draw){ L(0, 1.4f, .5f, 0); L(.5f, 0, 1, 1.4f); } return 1.0f;
    case 'X': if (draw){ L(0, 0, 1, 1.4f); L(0, 1.4f, 1, 0); } return 1.0f;
    case '.': if (draw){ A(0, .04f, .04f, 0, 360); } return 0.0f;
    case ' ': return 0.45f;
    default: return 0.5f;
    }
}

float qv_text_width(const char *s, float xh, float tracking){
    float w = 0;
    int n = (int)strlen(s);
    for (int i = 0; i < n; ++i){
        w += glyph(s[i], 0);
        if (i < n - 1) w += tracking;
    }
    return w * xh;
}

void qv_text_clear(qv_text *T){
    T->n = 0;
    T->len = 0;
}

/* centred on (cx, cy): the x-height band is centred vertically on cy */
void qv_text_add(qv_text *T, const char *s, float cx, float cy, float xh,
                 float tracking){
    cur_T = T;
    cur_s = xh;
    cur_x = cx - qv_text_width(s, xh, tracking) / 2.0f;
    cur_y = cy - xh / 2.0f;
    int n = (int)strlen(s);
    for (int i = 0; i < n; ++i){
        float adv = glyph(s[i], 1);
        cur_x += (adv + tracking) * xh;
    }
}
