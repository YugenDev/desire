/* PRETTY: inspired by "Pretty in Possible" (Caroline Polachek, Desire, I Want to Turn Into You).
 * Glassy FM electric-piano keys (tremolo, a bell tine) under a wordless airy "ah" through two cheap formants,
 * with a chorus-like detune. The picture is the album cover's world: a subway car on the commute, tunnel lights
 * streaking past the windows, swaying straps, ads that make no sense, a cave-painting map; notes lurch the car,
 * and held notes let daydream pearls rise.
 *
 *   K1 HAZE    dark and dreamy: low-pass, chorus, air      fog, softer pearls
 *   K2 VOICE   how loud the "ah" is, and its vowel          pearls rise faster and bigger
 *   K3 WOBBLE  tremolo and wow                              the car and the map sway
 *   K4 SHINE   FM brightness and the bell tine              the lights streak brighter and longer
 * (hidden) the same note over and over walks the coffee cup off the seat: it spills (CUE_COZY). */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct PAlgo {
    f32 r, idx, tdec;                            /* FM ratio, index, how fast the tine fades (s) */
    f32 bell, br, trem;                          /* the bell tine's level and ratio, tremolo Hz */
    f32 voc, v0, det, gain;                      /* the "ah"'s level, its first vowel (0 ah, .5 oh, 1 ee), chorus, level */
} PAlgo;

static const PAlgo PA[NALGO] = {
    {1.0f, 1.2f, 0.8f, 0.25f, 7.0f, 4.5f, 0.70f, 0.00f, 1.0f, 0.84f},    /* DREAM */
    {1.0f, 1.8f, 0.5f, 0.40f, 14.0f, 5.5f, 0.45f, 0.30f, 0.6f, 0.97f},   /* PRETTY */
    {2.0f, 1.0f, 1.4f, 0.20f, 7.0f, 2.5f, 0.60f, 0.50f, 1.5f, 0.55f},    /* STREAM */
    {1.0f, 0.6f, 2.0f, 0.10f, 7.0f, 3.2f, 1.00f, 0.00f, 0.8f, 0.72f},    /* LULL */
    {3.0f, 1.5f, 0.4f, 0.60f, 9.0f, 6.0f, 0.35f, 0.80f, 0.4f, 0.75f},    /* MIRROR */
    {1.0f, 2.4f, 0.25f, 0.50f, 14.0f, 7.0f, 0.50f, 0.20f, 0.5f, 0.95f},  /* SUGAR */
    {2.0f, 1.4f, 0.6f, 0.30f, 8.0f, 8.5f, 0.40f, 0.60f, 0.3f, 0.55f},    /* COMMUTE */
    {1.0f, 1.0f, 3.0f, 0.30f, 7.0f, 1.5f, 0.90f, 0.10f, 2.0f, 0.88f},    /* DAYDRM */
};
static const f32 VF[3][2] = {{800.0f, 1200.0f}, {450.0f, 850.0f}, {300.0f, 2200.0f}};   /* ah oh ee: two formants */

static void pretty_block(const Blk *b) { (void)b; }

static void pretty_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    v->u[0] = 0x9E77u + v->idx * 2654435u + v->serial * 40503u;
    if (v->env < 0.001f) {
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        for (i = 0; i < 5; i++) v->s[i] = 0.0f;
    }
}

static void pretty_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const PAlgo *a = &PA[b->algo];
    f32 hz = b->k[0], vo = b->k[1], wo = b->k[2], sh = b->k[3];
    f32 f = mtof(v->pitch + b->bend) * b->isr, age = v->age, isr = b->isr;
    f32 idx = a->idx * (0.35f + 1.65f * sh) * VEL_FM(v) * 0.16f;
    f32 cd = a->det * (0.15f + hz) * 0.012f, lpc = 0.95f - 0.8f * hz;
    f32 vamp = (0.03f + 0.55f * vo + 1.02f * vo * vo) * a->voc * 2.5f, air = 0.12f + 0.4f * hz;
    f32 pos = sat(a->v0 + 0.5f * vo) * 2.0f, fr, bf = minf(f * a->br, 0.45f), bl = a->bell * (0.1f + 1.5f * sh);
    f32 de = exp2fx(-1.4427f * isr / a->tdec), e = exp2fx(-1.4427f * age / a->tdec);
    f32 be = exp2fx(-1.4427f * 7.0f * age), bde = exp2fx(-1.4427f * 7.0f * isr);
    Svf f1, f2;
    f32 w = 0.0f, wv = 1.0f, fwm = f;                       /* tremolo and wow, refreshed every 8 samples */
    int i, vi = (int)pos;
    if (vi > 1) vi = 1;
    fr = pos - (f32)vi;
    svf_set(&f1, lerpf(VF[vi][0], VF[vi + 1][0], fr), 6.0f, isr);
    svf_set(&f2, lerpf(VF[vi][1], VF[vi + 1][1], fr), 9.0f, isr);
    for (i = 0; i < n; i++) {
        f32 fw;
        if ((i & 7) == 0) {
            w = tsin(v->ph[5]);
            wv = 1.0f - 0.7f * wo * (0.5f + 0.5f * w);
            fwm = f * (1.0f + 0.006f * wo * tsin(v->ph[5] + 0.25f));
        }
        fw = fwm;
        f32 pm = idx * (0.25f + 0.75f * e) * tsin(v->ph[1]);
        f32 k = (tsin(v->ph[0] + pm) + (bl * be > 0.0005f ? bl * be * tsin(v->ph[2]) : 0.0f)) * wv;
        f32 src = 0.5f * (saw_bl(v->ph[3], fw) + saw_bl(v->ph[4], fw * (1.0f + cd))) + air * noise_s(&v->u[0]);
        f32 lp, bp, y, voc;
        SVF_TICK(f1, v->s, src, lp, bp);
        voc = f1.k * bp;
        SVF_TICK(f2, v->s + 2, src, lp, bp);
        voc = (voc + 0.6f * f2.k * bp) * vamp * sat(age * 3.0f);
        y = k * 0.8f + voc;
        v->s[4] += (y - v->s[4]) * lpc;
        out[i] = softclip(v->s[4] * 0.9f) * a->gain;
        v->ph[0] += fw;
        v->ph[1] += fw * a->r;
        v->ph[2] += bf;
        v->ph[3] += fw;
        v->ph[4] += fw * (1.0f + cd);
        v->ph[5] += a->trem * isr;
        v->ph[0] -= (f32)(int)v->ph[0];
        v->ph[1] -= (f32)(int)v->ph[1];
        v->ph[2] -= (f32)(int)v->ph[2];
        v->ph[3] -= (f32)(int)v->ph[3];
        v->ph[4] -= (f32)(int)v->ph[4];
        v->ph[5] -= (f32)(int)v->ph[5];
        e *= de;
        be *= bde;
    }
}

/* ---- picture ---------------------------------------------------------------------------- */
typedef struct PScene { uint8_t day, crowd, mirror, station, spd; } PScene;   /* spd in tenths */
static const PScene SC[NALGO] = {
    {0, 0, 0, 0, 10}, {0, 1, 0, 0, 10}, {0, 0, 0, 0, 22}, {1, 0, 0, 0, 4},
    {0, 1, 1, 0, 12}, {1, 2, 0, 0, 8}, {0, 3, 0, 0, 16}, {1, 1, 0, 1, 2},
};
#define NB 4
static f32 bub[NB][4];                           /* pearls: x, y, radius, seed (radius 0: none) */
static f32 sw, swv, fl, lit[8], spawn, tp;
static uint32_t seen, nbub;
/* the egg: the same note over and over walks the coffee cup along the seat; keep on and it spills */
static f32 pot_x, pot_y, pot_v, pot_t, pot_p, pot_idle;
static uint32_t pot_seen;
static int pot_done;

static f32 hsh(uint32_t n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return (f32)(n & 0xFFFFu) * (1.0f / 65536.0f); }

static APART void cup(const Vis *vis)
{
    f32 tq = (f32)ifloor(vis->t * 0.5f) * 2.0f;
    int i;
    if (vis->hand != pot_seen) {
        pot_seen = vis->hand;
        if (pot_idle > 3.0f) pot_done = 0;       /* (ready again once the playing has stopped) */
        if (vis->hand_pitch == pot_p && !pot_done && pot_v == 0.0f && EGGS_ON) pot_x += 2.6f;
        pot_p = vis->hand_pitch;
        pot_idle = 0.0f;
    }
    pot_idle += vis->dt;
    pot_x = maxf(0.0f, pot_x - vis->dt * (pot_v == 0.0f ? 1.2f : 0.0f));
    if (pot_x > 24.0f || pot_v != 0.0f) {        /* over the end: down onto the floor, and that is that */
        pot_v += 600.0f * vis->dt;
        pot_y += pot_v * vis->dt;
        if (pot_y > 58.0f) {
            pot_v = pot_x = pot_y = 0.0f;
            pot_t = 1.0f;
            pot_done = 1;
            eng_cue(CUE_COZY);
        }
    }
    pot_t = maxf(0.0f, pot_t - vis->dt * 0.14f);
    if (pot_t > 0.0f) {                          /* the coffee on the floor, and the shards for a moment */
        g_ellipse(206.0f, 233.0f, 26.0f * (1.0f - pot_t * pot_t * 0.0f) * ease_out(1.0f - pot_t + 0.2f), 3.5f, 0.0f, 0.6f * sat(pot_t * 3.0f));
        if (pot_t > 0.86f)
            for (i = 0; i < 7; i++) {
                f32 u = (1.0f - pot_t) * 7.0f, an = -0.05f - 0.4f * hsh((uint32_t)i + 640u), r = (10.0f + 30.0f * hsh((uint32_t)i + 650u)) * u;
                f32 x = 206.0f + cos_turns(an) * r, y = 232.0f + sin_turns(an) * r + 60.0f * u * u;
                if (y < 233.0f) g_line(x, y, x + 4.0f * cos_turns(an * 3.0f + u), y + 4.0f * sin_turns(an * 3.0f + u), 1.6f, 1.0f - u * 0.7f);
            }
    }
    if (pot_t < 0.25f) {                         /* the cup (and after a while somebody puts another one there) */
        f32 bx = 192.0f + pot_x + 130.0f * pot_t, by = 177.0f + pot_y, q[8];
        q[0] = bx - 7.0f; q[1] = by - 11.0f; q[2] = bx + 7.0f; q[3] = by - 11.0f; q[4] = bx + 5.0f; q[5] = by; q[6] = bx - 5.0f; q[7] = by;
        g_mode(G_PAINT);
        g_rect(bx - 8.0f, by - 12.0f, 16.0f, 12.0f, 0.0f);
        g_mode(G_MAX);
        g_fill(q, 4, 0.95f);
        g_ring(bx + 8.0f, by - 6.0f, 3.5f, 1.5f, 0.9f);
        for (i = 0; i < 2; i++)                  /* steam */
            g_line(bx - 2.0f + 4.0f * (f32)i, by - 14.0f, bx - 2.0f + 4.0f * (f32)i + 2.5f * sin_turns(tq * 0.6f + (f32)i), by - 22.0f, 1.2f, 0.5f);
    }
}

static APART void person(f32 x, f32 s, f32 a)
{
    g_mode(G_PAINT);
    g_ellipse(x + s, 168.0f, 17.0f, 30.0f, 0.0f, 0.0f);
    g_mode(G_MAX);
    g_ellipse(x + s, 172.0f, 14.0f, 22.0f, 1.4f, a);
    g_disc(x + s * 1.4f, 143.0f, 8.5f, a * 0.8f);
    g_arc(x + s * 1.4f, 143.0f, 11.0f, 0.5f, 1.0f, 2.2f, a);     /* headphones */
}

/* the battery: the line's stations under the seat, lit as far as the charge reaches; on USB a train runs it */
static APART void route(const Vis *vis)
{
    f32 q, k;
    int i;
    if (vis->batt < 0.0f) return;
    q = 0.125f * (f32)ifloor(vis->batt * 48.0f + 0.5f);          /* stations, in eighths (6: full) */
    k = 0.25f * (f32)ifloor(4.0f * batt_blink(vis) + 0.5f);
    g_line(50.0f, 214.0f, 190.0f, 214.0f, 1.4f, 0.3f);
    for (i = 0; i < 6; i++) {
        f32 x = 50.0f + 28.0f * (f32)i, f = sat(q - (f32)i);    /* (clear of the pole at 120) */
        g_ring(x, 214.0f, 5.0f, 1.3f, 0.5f * k);
        if (f > 0.0f) g_disc(x, 214.0f, 1.5f + 3.5f * f, k);
    }
    if (q > 1.0f) g_line(50.0f, 214.0f, 50.0f + 28.0f * (minf(q, 6.0f) - 1.0f), 214.0f, 2.6f, 0.8f * k);
    if (vis->batt_usb) {
        f32 x = 50.0f + 4.0f * (f32)ifloor(35.0f * fractf(vis->t * 0.4f));
        g_rect(x - 8.0f, 202.0f, 16.0f, 6.0f, 0.9f);
        g_disc(x, 214.0f, 4.0f, 1.0f);
    }
}

static SMALL void pretty_draw(const Vis *vis)
{
    const PScene *s = &SC[vis->algo_t < 0.5f ? vis->algo_prev : vis->algo];
    f32 dt = vis->dt, t = vis->t, tq = (f32)ifloor(t * 0.5f) * 2.0f, hz = vis->k[0], vo = vis->k[1], wo = vis->k[2], sh = vis->k[3];
    f32 fade = 0.5f * (f32)ifloor(2.0f * (0.25f + 0.75f * absf(2.0f * vis->algo_t - 1.0f)) + 0.5f), spd = (f32)s->spd * 0.1f * (s->station ? 1.0f : 0.5f + vis->level * 2.0f), xy[18];
    int i, j, w, sust = 0;
    static const f32 PX[3] = {118.0f, 52.0f, 188.0f};

    if (vis->fresh) {
        seen = vis->notes;
        sw = swv = fl = spawn = tp = 0.0f;
        for (i = 0; i < 8; i++) lit[i] = 0.0f;
        for (i = 0; i < NB; i++) bub[i][2] = 0.0f;
        pot_x = pot_y = pot_v = pot_t = 0.0f;
        pot_seen = vis->hand;
        pot_done = 0;
    }
    if (vis->notes != seen) {                    /* a note: the car sways, a light flashes by, a station dot lights */
        seen = vis->notes;
        swv += (vis->last_pitch > 60.0f ? 1.0f : -1.0f) * (25.0f + 20.0f * wo);
        fl = 1.0f;
        lit[(int)vis->last_pitch & 7] = 1.0f;
    }
    spring_z(&sw, &swv, 0.0f, 7.0f, 0.2f, dt);
    fl = maxf(0.0f, fl - dt * 2.5f);
    tp += dt * spd * fl;                         /* the tunnel only streaks past while a note rings */
    for (i = 0; i < 8; i++) lit[i] = maxf(0.0f, lit[i] - dt * 1.2f);
    for (i = 0; i < NVOICE; i++)
        if (vis->v[i].on && vis->v[i].gate && vis->v[i].age > 0.3f) sust++;
    spawn += dt * ((sust ? 0.5f + 2.5f * vo : 0.08f * vo) + (s->station ? 0.5f : 0.0f));
    if (spawn >= 1.0f)
        for (i = 0; i < NB; i++)
            if (bub[i][2] <= 0.0f) {
                spawn = 0.0f;
                bub[i][0] = 20.0f + 200.0f * hsh(nbub * 7u + 1u);
                bub[i][1] = 236.0f;
                bub[i][2] = 7.0f + 9.0f * hsh(nbub * 5u + 3u) + 8.0f * vo;
                bub[i][3] = hsh(nbub++ * 3u + 9u);
                break;
            }

    g_dim(fade);
    /* the map above the windows, drawn like a cave painting: wobbly lines, dots, a hand */
    for (j = 0; j < 2; j++) {
        for (i = 0; i < 9; i++) {
            xy[i * 2] = 18.0f + 25.5f * (f32)i + 3.0f * (hsh((uint32_t)(i + j * 9)) - 0.5f) * 2.0f + wo * 2.0f * sin_turns(tq * 0.3f + (f32)(i + j));
            xy[i * 2 + 1] = 36.0f + 9.0f * (f32)j + 6.0f * hsh((uint32_t)(i * 3 + j + 40)) + wo * 2.0f * sin_turns(tq * 0.4f + (f32)i);
        }
        g_poly(xy, 9, 0, 2.2f, 0.55f);
        for (i = 0; i < 9; i++) {                /* (a lit station steps in 3 levels: a smooth fade repaints every frame) */
            f32 lq = 0.34f * (f32)ifloor(lit[(i + j * 3) & 7] * 3.0f + 0.99f);
            g_disc(xy[i * 2], xy[i * 2 + 1], 2.4f + 3.0f * lq, 0.6f + 0.4f * lq);
        }
    }
    for (i = 0; i < 3; i++) g_line(30.0f + 70.0f * (f32)i, 57.0f, 36.0f + 70.0f * (f32)i, 54.0f + 2.0f * hsh((uint32_t)i), 1.4f, 0.4f);   /* tally marks */
    /* the windows: night or day, tunnel lights streaking past (or pillars, in a station) */
    for (w = 0; w < 3; w++) {
        f32 x0 = 14.0f + 76.0f * (f32)w, wd = 64.0f, y0 = 64.0f, h = 58.0f;
        if (s->day) g_rect(x0, y0, wd, h, 0.18f + 0.1f * sh);
        if (fl > 0.0f) g_rect(x0, y0, wd, h, 0.3f * 0.5f * (f32)ifloor(fl * 2.0f + 0.99f) * (0.4f + sh));
        for (i = 0; i < 4; i++) {
            f32 sp = 0.4f + 0.7f * hsh((uint32_t)i + 11u), len = (s->station ? 2.5f : 6.0f + 10.0f * sh) * (0.5f + hsh((uint32_t)i + 21u));
            f32 u = fractf(hsh((uint32_t)(i + w * 7)) + tp * sp * 0.4f), x = x0 + wd - u * (wd + len), y = y0 + 8.0f + hsh((uint32_t)i + 31u + (uint32_t)w) * (h - 16.0f);
            f32 xa = maxf(x0 + 2.0f, x), xb = minf(x0 + wd - 2.0f, x + len), a = (0.45f + 0.5f * sh) * (s->day ? 0.6f : 1.0f);
            if (xb <= xa) continue;
            if (s->station) g_line(xa, y0 + 4.0f, xa, y0 + h - 4.0f, 3.0f, a);
            else {
                g_line(xa, y, xb, y, 2.0f, a);
                if (s->mirror) g_line(x0 + wd - (xb - x0), y + 6.0f, x0 + wd - (xa - x0), y + 6.0f, 1.4f, a * 0.5f);
            }
        }
        xy[0] = x0; xy[1] = y0; xy[2] = x0 + wd; xy[3] = y0; xy[4] = x0 + wd; xy[5] = y0 + h; xy[6] = x0; xy[7] = y0 + h;
        g_poly(xy, 4, 1, 2.4f, 0.9f);
    }
    /* the ads that make no sense: frames of scribble glyphs */
    for (j = 0; j < 3; j++) {
        f32 x0 = 24.0f + 70.0f * (f32)j + 0.0f * (f32)s->crowd;
        xy[0] = x0; xy[1] = 128.0f; xy[2] = x0 + 56.0f; xy[3] = 128.0f; xy[4] = x0 + 56.0f; xy[5] = 164.0f; xy[6] = x0; xy[7] = 164.0f;
        g_poly(xy, 4, 1, 1.6f, 0.7f);
        for (i = 0; i < 2; i++) {
            for (w = 0; w < 7; w++) {
                xy[w * 2] = x0 + 6.0f + 7.2f * (f32)w;
                xy[w * 2 + 1] = 140.0f + 14.0f * (f32)i + 6.0f * hsh((uint32_t)(j * 40 + i * 9 + w)) * (1.0f + 0.4f * wo * sin_turns(tq * 0.7f + (f32)w));
            }
            g_poly(xy, 7, 0, 1.4f, 0.55f);
        }
    }
    /* seat, floor, pole, straps */
    g_rect(10.0f, 177.0f, 220.0f, 8.0f, 0.5f);
    g_line(10.0f, 177.0f, 230.0f, 177.0f, 2.0f, 0.9f);
    g_line(0.0f, 232.0f, 240.0f, 232.0f, 2.0f, 0.5f);
    g_line(30.0f, 186.0f, 30.0f, 232.0f, 2.0f, 0.4f);
    g_line(210.0f, 186.0f, 210.0f, 232.0f, 2.0f, 0.4f);
    for (i = 0; i < (int)s->crowd; i++) person(PX[i], (f32)ifloor(0.4f * sw + 0.5f), 0.8f);
    g_line(120.0f, 60.0f, 120.0f, 232.0f, 3.5f, 0.85f);
    g_line(0.0f, 60.0f, 240.0f, 60.0f, 3.0f, 0.8f);
    for (i = 0; i < 4; i++) {
        f32 x = 40.0f + 53.0f * (f32)i, ex = x + (f32)ifloor(sw * (0.3f + 0.2f * (f32)(i & 1)) + 0.5f), ey = 94.0f;
        g_line(x, 60.0f, ex, ey, 1.8f, 0.75f);
        g_ellipse(ex, ey + 7.0f, 5.5f, 8.0f, 1.8f, 0.85f);
    }
    for (i = 0; i < 2; i++)                      /* fog: HAZE */
        if (hz > 0.03f) {
            f32 u = (f32)ifloor(fractf(tq * (0.015f + 0.006f * (f32)i) + (f32)i * 0.4f) * 42.0f) * 8.0f - 100.0f;
            g_beam(u, 100.0f + 60.0f * (f32)i, u + 90.0f, 100.0f + 60.0f * (f32)i, 14.0f, 16.0f, 0.4f * hz, 0.4f * hz, 1.0f);
        }
    /* the daydream: pearls rising */
    for (i = 0; i < NB; i++) {
        f32 *p = bub[i], r = p[2], a, px, py;
        if (r <= 0.0f) continue;
        p[1] -= dt * (14.0f + 14.0f * p[3] + 10.0f * vo);
        p[0] += dt * 6.0f * sin_turns(t * 0.2f + p[3] * 6.0f);
        if (p[1] < -r) { p[2] = 0.0f; continue; }
        a = sat(p[1] * (1.0f / 50.0f)) * sat((250.0f - p[1]) * (1.0f / 20.0f)) * (1.0f - 0.35f * hz);
        px = 2.0f * (f32)ifloor(p[0] * 0.5f);    /* pearls step in 2 px: a smooth drift repaints them every frame */
        py = 3.0f * (f32)ifloor(p[1] * (1.0f / 3.0f));
        g_ring(px, py, r, 1.3f, 0.8f * a);
        g_disc(px - r * 0.35f, py - r * 0.35f, 1.6f, a);
    }
    cup(vis);
    route(vis);
    g_dim(1.0f);
}

const InstDef inst_pretty = {
    "REVERIE",
    {255, 196, 214},
    {"HAZE", "VOICE", "WOBBLE", "SHINE"},
    {"DREAM", "GLIMMER", "STREAM", "LULL", "MIRROR", "SUGAR", "COMMUTE", "DRIFT"},
    {{40, 50, 35, 50}, 0, {0, 60, 100, 50}, {0, 55, 0, 0}, {8, 4, 30, 42}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    pretty_block, pretty_note, pretty_render, 0, pretty_draw,
};
