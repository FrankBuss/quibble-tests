/*-------------little_light.c-------------------------------------------------//

 Little Light: a one minute film drawn with Quibble.

 The pictures are in little_light.qbl and scribbles/. This file is only the
 director: for every frame it decides where everything is (direct), hands
 those numbers to the poems and runs them (shoot).

     little_light still <seconds> <out.png>     one frame
     little_light film [first] [last]           frames as raw rgb24 on stdout

//----------------------------------------------------------------------------*/

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "quibble.h"

#define WIDTH 1920
#define HEIGHT 1080
#define FPS 30
#define SECONDS 60
#define PI 3.14159265f

/*----------------------------------------------------------------------------//
    Everything the poems need to know about one frame
//----------------------------------------------------------------------------*/

typedef struct {
    float dream, big, tilt, sway, power;
} shine;

enum { PETALS, LOTUS, PINWHEEL, STARBURST, SUN, SHINES };
static char *shine_names[SHINES] =
    {"petals", "lotus", "pinwheel", "starburst", "sun"};

typedef struct {
    float time;

    /* camera: what it looks at and how much of the world it sees */
    float cam_x, cam_y, cam_wide;
    float fade;

    /* weather */
    float wind, rain, shelter, part, moonrise, moonlight, starlight;

    /* the little light */
    quibble_point_2D home;
    float big, tilt, tall, power;
    float open, wide, arc, smile, gasp;
    quibble_point_2D gaze;
    shine shines[SHINES];
    float glare;

    /* one big raindrop */
    quibble_point_2D drop;
    float drop_power, drop_wobble, drop_flat;
    quibble_point_2D splash_at;
    float splash_age;

    /* the tree */
    float grown, wag, lush, bloom, wake, calm, flurry;
} scene;

/*----------------------------------------------------------------------------//
    Timing helpers
//----------------------------------------------------------------------------*/

typedef struct { float t, v; } key;

/* the value of a list of keys at time t, easing from one key to the next */
static float track(const key *keys, int n, float t){
    if (t <= keys[0].t){
        return keys[0].v;
    }
    for (int i = 1; i < n; ++i){
        if (t < keys[i].t){
            float u = (t - keys[i-1].t) / (keys[i].t - keys[i-1].t);
            u = u * u * (3 - 2 * u);
            return keys[i-1].v + (keys[i].v - keys[i-1].v) * u;
        }
    }
    return keys[n-1].v;
}
#define TRACK(keys, t) track(keys, sizeof(keys) / sizeof(keys[0]), t)

static float clampf(float v, float lo, float hi){
    return v < lo ? lo : (v > hi ? hi : v);
}

static float ramp(float t, float from, float to){
    float u = clampf((t - from) / (to - from), 0, 1);
    return u * u * (3 - 2 * u);
}

/* 0 before `at`, then up to 1 with one overshoot */
static float spring(float t, float at, float speed){
    if (t < at){
        return 0;
    }
    float s = (t - at) * speed;
    return 1 - expf(-5.0f * s) * cosf(9.0f * s);
}

/* a wobble that starts at `at` and dies away */
static float jolt(float t, float at, float speed){
    if (t < at){
        return 0;
    }
    float s = (t - at) * speed;
    return expf(-4.0f * s) * sinf(13.0f * s);
}

/* 1 while the eyes are shut for a blink at `at` */
static float blink(float t, float at){
    float d = t - at;
    if (d < -0.07f || d > 0.14f){
        return 0;
    }
    return d < 0 ? 1 + d / 0.07f : 1 - d / 0.14f;
}

/* the ground, as in scribbles/weather.qbl */
static float ground_at(float x){
    float gx = (x - 0.6f) / 13.0f;
    return 5.2f - 3.2f * sqrtf(1.0f - gx * gx);
}

/*----------------------------------------------------------------------------//
    The story
//----------------------------------------------------------------------------*/

#define REST_X -0.55f
#define SIZE 0.5f

/* the moments a big drop lands, and where */
#define PLOP 8.0f           /* on the little light's head: the hiccup */
#define PLOP_SPROUT 10.45f  /* on the sprout */
#define PLOP_LEAF 36.6f     /* from a leaf, much later */

/* the moments it shines */
#define HICCUP 8.12f
#define SHINE_1 12.0f
#define SHINE_2 16.6f
#define SHINE_3 23.6f
#define SHINE_4 40.0f

static void direct(float t, scene *s){
    memset(s, 0, sizeof(*s));
    s->time = t;

    /* camera: far away, in to the little light, back out as the tree
       grows, in once more when it is worn out, and out for the end */
    static const key cam_x[] = {{1.5f, 0.6f}, {6.0f, -0.2f}, {11.5f, -0.1f},
        {14.5f, 0.15f}, {16.5f, 0.15f}, {22, 0.4f}, {24, 0.4f}, {33, 0.9f},
        {36.4f, 0.15f}, {39.3f, 0.15f}, {42.6f, 1.2f}, {60, 1.3f}};
    static const key cam_y[] = {{1.5f, -1.15f}, {6.0f, 1.15f}, {11.5f, 1.15f},
        {14.5f, 0.75f}, {16.5f, 0.75f}, {22, -0.1f}, {24, -0.1f}, {33, -0.9f},
        {36.4f, 0.55f}, {39.3f, 0.55f}, {42.6f, -1.1f}, {60, -1.1f}};
    static const key cam_wide[] = {{1.5f, 13.6f}, {6.0f, 4.6f}, {11.5f, 4.6f},
        {14.5f, 6.0f}, {16.5f, 6.0f}, {22, 8.6f}, {24, 8.6f}, {33, 12.0f},
        {36.4f, 6.4f}, {39.3f, 6.4f}, {42.6f, 12.8f}, {60, 12.4f}};
    s->cam_x = TRACK(cam_x, t);
    s->cam_y = TRACK(cam_y, t);
    s->cam_wide = TRACK(cam_wide, t);
    s->fade = ramp(t, 0.1f, 1.6f) * (1 - ramp(t, 58.2f, 59.8f));

    /* weather: it rains until the tree is in bloom, then the sky clears */
    s->wind = 0.6f * sinf(0.9f * t) + 0.4f * sinf(2.3f * t + 1.0f);
    s->rain = 1 - ramp(t, 44.0f, 48.5f);
    s->part = ramp(t, 44.5f, 52.0f);
    s->moonrise = ramp(t, 43.6f, 45.4f);
    s->moonlight = ramp(t, 46.0f, 51.5f);
    s->starlight = ramp(t, 45.5f, 52.0f);

    /* the tree: every time the little light shines, it grows */
    static const key grown[] = {{8.38f, 0}, {9.0f, 1.0f}, {12.3f, 1.0f},
        {14.8f, 2.0f}, {16.8f, 2.0f}, {22.3f, 4.0f}, {24.0f, 4.0f},
        {33.5f, 7.0f}, {38.0f, 7.6f}, {40.2f, 7.6f}, {44.5f, 8.0f}};
    static const key lush[] = {{8.3f, 0}, {10.0f, 1.3f}, {12.2f, 1.3f},
        {15.0f, 2.6f}, {16.8f, 2.6f}, {22.3f, 5.0f}, {24.0f, 5.0f},
        {33.5f, 9.5f}, {40.2f, 9.5f}, {45.0f, 15.0f}};
    s->grown = TRACK(grown, t);
    s->lush = TRACK(lush, t);
    s->wag = jolt(t, 8.45f, 1.6f) + 1.4f * jolt(t, PLOP_SPROUT, 1.8f);
    s->shelter = 0.95f * ramp(s->grown, 5.3f, 7.2f);
    s->bloom = ramp(t, SHINE_4 + 0.3f, 46.0f);
    s->wake = ramp(t, 41.6f, 47.5f);
    s->calm = ramp(t, 55.5f, 58.6f);
    s->flurry = t - 46.5f;

    /* how it shines: each time a different disk-turned-flame */
    shine *petals = &s->shines[PETALS];
    shine *lotus = &s->shines[LOTUS];
    shine *pinwheel = &s->shines[PINWHEEL];
    shine *starburst = &s->shines[STARBURST];
    shine *sun = &s->shines[SUN];

    float puff = ramp(t, HICCUP, HICCUP + 0.3f) * (1 - ramp(t, 8.5f, 9.4f));
    petals->dream = 0.42f * puff
                    + spring(t, SHINE_1, 1.5f) * (1 - ramp(t, 15.0f, 16.1f));
    petals->big = SIZE * (1 + 0.9f * petals->dream);
    petals->tilt = 0.25f * t;
    petals->sway = 0.25f * sinf(1.1f * t);
    petals->power = 0.45f * ramp(petals->dream, 0.0f, 0.08f);

    lotus->dream = 0.62f * spring(t, SHINE_2, 1.4f)
                   * (1 - 0.6f * ramp(t, 23.0f, 24.3f));
    lotus->big = SIZE * (1 + 2.0f * lotus->dream);
    lotus->tilt = -0.18f * t;
    lotus->sway = 0.22f * sinf(0.9f * t + 1.0f);
    lotus->power = 0.45f * ramp(lotus->dream, 0.0f, 0.08f)
                   * (1 - ramp(t, 23.2f, 24.5f));

    pinwheel->dream = 0.45f + 0.55f * spring(t, SHINE_3, 1.4f);
    pinwheel->big = SIZE * (1 + 1.8f * pinwheel->dream);
    pinwheel->tilt = 0.5f * (t - SHINE_3) + 0.05f * (t - SHINE_3) * (t - SHINE_3);
    pinwheel->sway = 0.3f * sinf(0.8f * t);
    pinwheel->power = 0.45f * ramp(t, 23.3f, 24.3f) * (1 - ramp(t, 28.2f, 29.8f));

    starburst->dream = 0.5f + 0.5f * ramp(t, 28.0f, 29.6f)
                       - 1.0f * ramp(t, 33.6f, 35.2f);
    starburst->big = SIZE * (1 + 1.7f * starburst->dream);
    starburst->tilt = -0.3f * t;
    starburst->sway = 0.3f * sinf(0.7f * t + 2.0f);
    starburst->power = 0.45f * ramp(t, 28.0f, 29.6f) * (1 - ramp(t, 34.2f, 35.2f));

    sun->dream = spring(t, SHINE_4, 1.1f) * (1 - 0.25f * ramp(t, 50.0f, 58.0f));
    sun->big = SIZE * (1 + 1.1f * sun->dream);
    sun->tilt = 0.10f * t;
    sun->sway = 0.22f * sinf(0.6f * t);
    sun->power = 0.45f * ramp(sun->dream, 0.0f, 0.08f)
                 * (1 - 0.4f * ramp(t, 55.0f, 59.0f));

    float shining = 0;
    for (int i = 0; i < SHINES; ++i){
        float level = s->shines[i].dream * s->shines[i].power / 0.45f;
        shining = fmaxf(shining, level);
    }
    s->glare = (0.20f + 0.95f * shining) * ramp(t, 0.8f, 3.0f);

    /* the little light itself: asleep in the rain, woken by a drop, and
       then it has an idea */
    float sitting = ground_at(REST_X) - SIZE + 0.07f;
    float breath = 0.012f * sinf(2.2f * t);
    float squeeze = 0;          /* the crouch before it shines */
    float hop = 0;
    static const float pops[] = {SHINE_1, SHINE_2, SHINE_3, SHINE_4};
    for (int i = 0; i < 4; ++i){
        squeeze += ramp(t, pops[i] - 0.8f, pops[i] - 0.1f)
                   * (1 - ramp(t, pops[i] - 0.02f, pops[i] + 0.06f));
        hop += jolt(t, pops[i], 1.3f);
    }
    float laugh = ramp(t, 17.3f, 18.0f) * (1 - ramp(t, 21.5f, 22.5f))
                  + ramp(t, 42.5f, 43.5f) * (1 - ramp(t, 47.0f, 48.0f));
    float plopped = jolt(t, PLOP, 1.5f) + 0.5f * jolt(t, PLOP_LEAF, 1.5f)
                    + 0.35f * jolt(t, 4.9f, 1.5f);

    s->home = qb_point_2D(REST_X, sitting - 0.10f * shining
                                  - 0.05f * fabsf(hop));
    s->big = SIZE;
    s->power = 0.25f * (0.45f + 0.55f * ramp(t, 4.8f, 6.0f))
               * (1 - 0.45f * ramp(t, 35.0f, 37.0f) * (1 - ramp(t, 38.5f, 40.0f)));
    s->tall = 1 + breath - 0.14f * squeeze + 0.16f * hop - 0.16f * plopped
              + 0.03f * laugh * sinf(19.0f * t);
    s->tilt = 0.05f * sinf(0.7f * t) * ramp(t, 6.0f, 7.0f)
              + 0.10f * sinf(2.6f * (t - SHINE_3)) * ramp(t, 24.5f, 25.5f)
                * (1 - ramp(t, 28.5f, 29.5f));

    /* eyes: shut while it sleeps and when it squeezes; wide when surprised */
    float open = ramp(t, 5.0f, 5.5f) * (1 - 0.55f * ramp(t, 5.5f, 5.8f))
                 + 0.55f * ramp(t, 6.0f, 6.3f);
    open *= 1 - squeeze;
    static const float blinks[] = {7.1f, 9.75f, 10.0f, 11.0f, 13.9f, 15.6f,
        18.5f, 20.9f, 22.8f, 25.4f, 27.3f, 30.2f, 32.0f, 34.4f, 35.9f, 37.9f,
        38.9f, 42.6f, 44.8f, 47.2f, 49.9f, 52.4f, 54.4f};
    for (int i = 0; i < (int)(sizeof(blinks) / sizeof(blinks[0])); ++i){
        open *= 1 - blink(t, blinks[i]);
    }
    open *= 1 - 0.9f * (blink(t, PLOP + 0.03f) + blink(t, PLOP_LEAF + 0.03f));
    float tired = ramp(t, 35.0f, 36.2f) * (1 - ramp(t, 37.2f, 38.2f));
    open *= 1 - 0.45f * tired;
    open *= 1 - s->calm;
    s->open = open;
    s->arc = t < 5.9f ? 1.3f : -1.5f;

    float startled = ramp(t, PLOP + 0.1f, PLOP + 0.25f) * (1 - ramp(t, 9.3f, 10.0f));
    float amazed = ramp(t, 40.4f, 40.7f) * (1 - ramp(t, 43.0f, 44.0f));
    float wowed = ramp(t, SHINE_1 + 0.1f, SHINE_1 + 0.3f)
                  * (1 - ramp(t, 13.2f, 13.9f));
    s->wide = 1 + 0.16f * startled + 0.12f * wowed + 0.16f * amazed
              - 0.05f * tired;
    /* the mouth is quicker than the eyes */
    s->gasp = clampf(ramp(t, PLOP + 0.1f, PLOP + 0.25f) * (1 - ramp(t, 9.4f, 9.75f))
                     + 0.8f * ramp(t, SHINE_1 + 0.1f, SHINE_1 + 0.3f)
                       * (1 - ramp(t, 13.3f, 13.65f))
                     + ramp(t, 40.4f, 40.7f) * (1 - ramp(t, 43.2f, 43.55f)),
                     0, 1);

    static const key smile[] = {{5.0f, 0.1f}, {6.4f, -0.1f}, {7.6f, -0.45f},
        {8.0f, -0.45f}, {9.6f, 0.0f}, {10.8f, 0.35f}, {11.4f, 0.7f},
        {12.4f, 1.0f}, {15.2f, 1.0f}, {16.0f, 0.65f}, {16.8f, 1.0f},
        {34.5f, 1.0f}, {35.6f, 0.45f}, {38.0f, 0.5f}, {39.0f, 0.9f},
        {60.0f, 0.9f}};
    s->smile = TRACK(smile, t);

    /* where it looks: at the rain, at the sprout (to its right), up into
       the tree as that grows */
    static const key gaze_x[] = {{6.0f, 0}, {6.5f, -0.6f}, {7.3f, 0.5f},
        {7.7f, 0.1f}, {8.3f, 0}, {8.9f, 0.9f}, {9.6f, 0.95f}, {10.2f, 0.3f},
        {10.6f, 0.95f}, {11.2f, 0.9f}, {11.8f, 0.2f}, {12.6f, 0.9f},
        {14.6f, 0.8f}, {15.4f, 0.0f}, {16.2f, 0.85f}, {18.0f, 0.7f},
        {21.0f, 0.5f}, {22.6f, 0.0f}, {23.4f, 0.6f}, {30.0f, 0.5f},
        {33.0f, 0.3f}, {35.4f, 0.0f}, {36.9f, 0.1f}, {38.4f, 0.5f},
        {39.2f, 0.0f}, {40.6f, 0.5f}, {44.0f, 0.2f}, {47.0f, 0.7f},
        {50.0f, -0.3f}, {53.0f, 0.5f}, {55.0f, 0.2f}};
    static const key gaze_y[] = {{6.0f, 0}, {6.5f, -0.8f}, {7.3f, -0.8f},
        {7.7f, 0.5f}, {8.3f, -0.2f}, {8.9f, 0.6f}, {9.6f, 0.7f}, {10.2f, -0.8f},
        {10.6f, 0.7f}, {11.2f, 0.5f}, {11.8f, 0.0f}, {12.6f, 0.4f},
        {14.6f, -0.6f}, {15.4f, 0.0f}, {16.2f, -0.5f}, {18.0f, -0.8f},
        {21.0f, -0.9f}, {22.6f, 0.0f}, {23.4f, -0.8f}, {33.0f, -0.95f},
        {35.4f, 0.3f}, {36.9f, -0.9f}, {38.4f, -0.9f}, {39.2f, 0.0f},
        {40.6f, -0.85f}, {47.0f, -0.9f}, {50.0f, -0.8f}, {53.0f, -0.85f},
        {55.0f, -0.4f}};
    s->gaze = qb_point_2D(TRACK(gaze_x, t), TRACK(gaze_y, t));

    /* the big drops */
    float head = s->home.y - SIZE * s->tall;
    static const float lands[] = {PLOP, PLOP_SPROUT, PLOP_LEAF};
    float land_x[] = {REST_X - 0.04f, 0.93f, REST_X + 0.05f};
    float land_y[] = {head + 0.03f, ground_at(0.9f) - 0.5f, head + 0.03f};
    float from_y[] = {-9.0f, -9.0f, -1.5f};
    for (int i = 0; i < 3; ++i){
        float before = lands[i] - t;
        if (before > -0.07f && before < 2.2f){
            float fall = before > 0 ? before : 0;
            float y = land_y[i] - 5.0f * fall;
            if (y > from_y[i]){
                s->drop = qb_point_2D(land_x[i], y - 0.11f);
                s->drop_power = 1;
                s->drop_wobble = sinf(11.0f * t);
                s->drop_flat = before > 0 ? 0 : -before / 0.07f;
            }
        }
        if (before <= 0 && before > -0.55f){
            s->splash_at = qb_point_2D(land_x[i], land_y[i]);
            s->splash_age = -before;
        }
    }
}

/*----------------------------------------------------------------------------//
    Running the poems
//----------------------------------------------------------------------------*/

static quibble_program qp;
static quibble_pixels canvas;       /* twice the size of the picture */
static quibble_pixels picture;
static quibble_simple_camera qcam;
static cl_mem light;
static int num_bins;

static void set_float(char *poem, char *name, float value){
    char arg[64];
    snprintf(arg, sizeof(arg), "float %s", name);
    qb_set_arg(&qp, poem, arg, &value);
}

static void set_point(char *poem, char *name, quibble_point_2D value){
    char arg[64];
    snprintf(arg, sizeof(arg), "quibble_point_2D %s", name);
    qb_set_arg(&qp, poem, arg, &value);
}

/* poems that add light take the camera and the light table */
static void lit(char *poem){
    qb_set_args(&qp, poem, 2, "quibble_simple_camera qcam", &qcam,
                "__global uint *light", &light);
}

/* poems that draw solid things take the canvas and the camera */
static void solid(char *poem){
    qb_set_args(&qp, poem, 2, "quibble_pixels_prgba8888 qps", canvas,
                "quibble_simple_camera qcam", &qcam);
}

static void run(char *poem, size_t threads){
    qb_run(qp, poem, threads + (256 - threads % 256) % 256, 256);
}

/* the lamp: where the little light is and how strongly it shines on things */
static void lamp(char *poem, scene *s){
    set_point(poem, "lamp", s->home);
    set_float(poem, "glare", s->glare);
}

static void rain(scene *s, float near_from, float near_to, size_t threads){
    lit("rain");
    set_float("rain", "time", s->time);
    set_float("rain", "power", 0.9f * s->rain);
    set_float("rain", "near_from", near_from);
    set_float("rain", "near_to", near_to);
    lamp("rain", s);
    set_float("rain", "lamp_size", s->big);
    set_point("rain", "roof", qb_point_2D(1.5f, -2.0f));
    set_float("rain", "roof_wide", 3.3f);
    set_float("rain", "roof_tall", 2.1f);
    set_float("rain", "shelter", s->shelter);
    run("rain", threads);
}

static void shoot(scene *s){
    /* the canvas is twice as big as the picture; the camera sees a little
       less than a whole number of bins so that rounding never adds one */
    float ppu = 2 * WIDTH / s->cam_wide;
    qcam = qb_create_simple_camera(ppu, (2 * WIDTH - 0.25f) / ppu,
                                   (2 * HEIGHT - 0.25f) / ppu,
                                   s->cam_x, s->cam_y);
    float exposure = 1.5e-7f * ppu * ppu;
    float gamma = 2.2f;
    float top = s->cam_y - HEIGHT / ppu;
    quibble_point_2D moon_at = qb_point_2D(-3.7f, -3.85f);

    /* 1. light behind everything: stars, moon, far rain, the shining */
    qb_set_args(&qp, "wipe", 2, "__global uint *light", &light,
                "int num_bins", &num_bins);
    run("wipe", num_bins);

    if (s->starlight > 0){
        lit("stars");
        set_float("stars", "time", s->time);
        set_float("stars", "power", 16.0f * s->starlight);
        run("stars", 131072);
    }
    if (top < -2.5f && s->moonrise > 0){
        lit("moon");
        set_point("moon", "place", moon_at);
        set_float("moon", "power", 1.6f * s->moonrise);
        run("moon", 262144);
    }
    if (s->rain > 0){
        rain(s, 0.0f, 0.55f, 524288);
    }
    for (int i = 0; i < SHINES; ++i){
        shine *sh = &s->shines[i];
        if (sh->power > 0 && sh->dream > 0){
            lit(shine_names[i]);
            set_point(shine_names[i], "home", s->home);
            set_float(shine_names[i], "big", sh->big);
            set_float(shine_names[i], "tilt", sh->tilt);
            set_float(shine_names[i], "dream", sh->dream);
            set_float(shine_names[i], "sway", sh->sway);
            set_float(shine_names[i], "power", sh->power);
            run(shine_names[i], 1048576);
        }
    }

    solid("develop");
    qb_set_arg(&qp, "develop", "__global uint *light", &light);
    set_float("develop", "exposure", exposure);
    set_float("develop", "gamma", gamma);
    set_float("develop", "dusk", 1.0f);
    set_float("develop", "moonlight", s->moonlight);
    run("develop", num_bins);

    /* 2. solid things, each with its priority: clouds, hill, tree, grass */
    if (top < -3.4f && s->part < 0.99f){
        solid("clouds");
        set_float("clouds", "time", s->time);
        set_float("clouds", "part", s->part);
        set_point("clouds", "moon_at", moon_at);
        set_float("clouds", "moonlight", s->moonlight);
        run("clouds", 2097152);
    }

    solid("ground");
    lamp("ground", s);
    set_float("ground", "moonlight", s->moonlight);
    run("ground", 1048576);

    if (s->grown > 0){
        solid("tree");
        set_float("tree", "grown", s->grown);
        set_float("tree", "wind", s->wind);
        lamp("tree", s);
        set_float("tree", "moonlight", s->moonlight);
        run("tree", 1048576);

        if (s->grown < 3.5f){
            solid("sprout");
            set_float("sprout", "grown", s->grown);
            set_float("sprout", "wind", s->wind);
            set_float("sprout", "wag", s->wag);
            lamp("sprout", s);
            set_float("sprout", "moonlight", s->moonlight);
            run("sprout", 262144);
        }
        if (s->grown > 1.2f){
            solid("leaves");
            set_float("leaves", "time", s->time);
            set_float("leaves", "grown", s->grown);
            set_float("leaves", "wind", s->wind);
            lamp("leaves", s);
            set_float("leaves", "moonlight", s->moonlight);
            run("leaves", 2097152);
        }
    }

    if (s->grown > 6.5f){
        solid("blossoms");
        set_float("blossoms", "time", s->time);
        set_float("blossoms", "grown", s->grown);
        set_float("blossoms", "wind", s->wind);
        set_float("blossoms", "bloom", s->bloom);
        lamp("blossoms", s);
        set_float("blossoms", "moonlight", s->moonlight);
        run("blossoms", 1048576);
    }
    if (s->flurry > 0){
        solid("flurry");
        set_float("flurry", "since", s->flurry);
        set_float("flurry", "wind", s->wind);
        set_float("flurry", "moonlight", s->moonlight);
        run("flurry", 262144);
    }

    if (s->lush > 0){
        solid("meadow");
        set_float("meadow", "time", s->time);
        set_float("meadow", "wind", s->wind);
        lamp("meadow", s);
        set_float("meadow", "lush", s->lush);
        set_float("meadow", "moonlight", s->moonlight);
        run("meadow", 524288);
    }

    solid("grass");
    set_float("grass", "time", s->time);
    set_float("grass", "wind", s->wind);
    lamp("grass", s);
    set_float("grass", "lush", s->lush);
    set_float("grass", "moonlight", s->moonlight);
    run("grass", 1048576);

    /* 3. light in front of them: near rain, the little light, blossoms */
    run("wipe", num_bins);

    if (s->rain > 0){
        rain(s, 0.55f, 1.01f, 1048576);
    }
    if (s->drop_power > 0){
        lit("drip");
        set_point("drip", "drop", s->drop);
        set_float("drip", "girth", 0.11f);
        set_float("drip", "shake", s->drop_wobble);
        set_float("drip", "flat", s->drop_flat);
        set_float("drip", "power", 2.0f * s->drop_power);
        run("drip", 262144);
    }
    if (s->splash_age > 0){
        lit("splash");
        set_point("splash", "place", s->splash_at);
        set_float("splash", "age", s->splash_age);
        set_float("splash", "power", 6.0f);
        run("splash", 131072);
    }

    quibble_pcolor_rgba8888 skin = qb_pcolor_rgba8888(1.0, 0.74, 0.22, 1, 0);
    lit("body");
    set_point("body", "home", s->home);
    set_float("body", "big", s->big);
    set_float("body", "tilt", s->tilt);
    set_float("body", "tall", s->tall);
    qb_set_arg(&qp, "body", "quibble_pcolor_rgba8888 skin", &skin);
    set_float("body", "power", s->power);
    run("body", 1048576);

    if (s->wake > 0){
        lit("friends");
        set_float("friends", "grown", s->grown);
        set_float("friends", "wind", s->wind);
        set_float("friends", "wake", s->wake);
        set_float("friends", "power", 1.2f);
        run("friends", 262144);
    }

    solid("overlay");
    qb_set_arg(&qp, "overlay", "__global uint *light", &light);
    set_float("overlay", "exposure", exposure);
    set_float("overlay", "gamma", gamma);
    run("overlay", num_bins);

    /* 4. faces on top of everything */
    solid("face");
    set_point("face", "home", s->home);
    set_float("face", "big", s->big);
    set_float("face", "tilt", s->tilt);
    set_float("face", "tall", s->tall);
    set_float("face", "open", s->open);
    set_float("face", "wide", s->wide);
    set_float("face", "arc", s->arc);
    set_point("face", "gaze", s->gaze);
    set_float("face", "smile", s->smile);
    set_float("face", "gasp", s->gasp);
    run("face", 262144);

    if (s->wake > 0){
        solid("friend_faces");
        set_float("friend_faces", "time", s->time);
        set_float("friend_faces", "grown", s->grown);
        set_float("friend_faces", "wind", s->wind);
        set_float("friend_faces", "wake", s->wake);
        set_point("friend_faces", "friend", s->home);
        set_float("friend_faces", "calm", s->calm);
        run("friend_faces", 262144);
    }

    /* 5. down to the size of the picture */
    qb_set_args(&qp, "shrink", 2, "quibble_pixels_prgba8888 big", canvas,
                "quibble_pixels_prgba8888 qps", picture);
    set_float("shrink", "fade", s->fade);
    run("shrink", WIDTH * HEIGHT);
    qb_pixels_device_to_host(picture);
}

/*----------------------------------------------------------------------------//
    Main
//----------------------------------------------------------------------------*/

int main(int argc, char **argv){
    if (argc < 2 || (strcmp(argv[1], "still") != 0
                     && strcmp(argv[1], "film") != 0)){
        fprintf(stderr, "usage: %s still <seconds> <out.png>\n"
                        "       %s film [first] [last] > frames.rgb\n",
                argv[0], argv[0]);
        return 1;
    }

    /* Quibble prints the OpenCL build log on stdout. The frames go there
       too, so keep that way out for them and send the rest to stderr. */
    FILE *frames = fdopen(dup(1), "wb");
    dup2(2, 1);

    qp = qb_parse_program_file("little_light.qbl");
    qb_configure_program(&qp, 0, 0);

    canvas = qb_create_pixel_array(qp, 2 * WIDTH, 2 * HEIGHT, PRGBA8888);
    picture = qb_create_pixel_array(qp, WIDTH, HEIGHT, PRGBA8888);

    /* the light table: four unsigned ints for every bin of the canvas */
    cl_int err;
    num_bins = 4 * WIDTH * HEIGHT;
    light = clCreateBuffer(qp.context, CL_MEM_READ_WRITE,
                           4 * sizeof(cl_uint) * num_bins, NULL, &err);
    cl_check(err);

    scene s;
    if (strcmp(argv[1], "still") == 0 && argc > 3){
        direct(atof(argv[2]), &s);
        shoot(&s);
        qb_write_png_file(argv[3], picture);
    }
    else {
        int first = argc > 2 ? atoi(argv[2]) : 0;
        int last = argc > 3 ? atoi(argv[3]) : FPS * SECONDS - 1;
        unsigned char *rgb = malloc(3 * WIDTH * HEIGHT);
        quibble_pcolor_rgba8888 *pixels = picture.host_data;

        for (int frame = first; frame <= last; ++frame){
            direct((float)frame / FPS, &s);
            shoot(&s);
            for (int i = 0; i < WIDTH * HEIGHT; ++i){
                rgb[3 * i] = pixels[i].red;
                rgb[3 * i + 1] = pixels[i].green;
                rgb[3 * i + 2] = pixels[i].blue;
            }
            fwrite(rgb, 3, WIDTH * HEIGHT, frames);
            if (frame % 30 == 0){
                fprintf(stderr, "frame %d\n", frame);
            }
        }
        free(rgb);
    }
    fclose(frames);

    clReleaseMemObject(light);
    qb_free_program(qp);
    qb_free_pixels(canvas);
    qb_free_pixels(picture);

    return 0;
}
