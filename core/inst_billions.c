/* BILLIONS: inspired by "Billions" (Caroline Polachek, Desire, I Want to Turn Into You): glassy sky-blue
 * plucks and bells with a shimmer that blooms after the attack, a slinky bass, a soft choir. Two operators
 * of FM with inharmonic sparkle partials, an octave-up pair of slowly detuned partials (the shimmer), a
 * tremolo that glints, and grains of sea salt. The picture is glitter rising off the sea like spray; each
 * note flares and bursts it outward from the centre.
 *
 *   K1 SHINE   FM brightness and sparkle (CHOIR: the vowel)   bigger, brighter glints (more stars)
 *   K2 SHIMMR  the octave-up shimmer                          more particles in the sky
 *   K3 DECAY   how long it rings                              slower rise, and the bursts hang about
 *   K4 SWAY    tremolo and vibrato                            drift sways, the sea heaves, twinkling quickens
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct BA {
    f32 mr, idx;                                 /* the modulator's ratio and FM index */
    f32 dec;                                     /* how long it rings, against the knob */
    f32 hi;                                      /* how much faster the sparkle partials die */
    f32 oct;                                     /* octaves up or down */
    f32 r2, a2, r3, a3;                          /* the two sparkle partials: ratio and level */
    f32 shim, shr;                               /* the shimmer's level and ratio (2: an octave up, 1: a chorus) */
    f32 rate, td;                                /* tremolo rate in Hz and its depth */
    f32 zap;                                     /* a slink: semitones it starts high */
    f32 grain;                                   /* sea-salt grains */
    int formant;                                 /* the modulator and sparkles are harmonics a vowel weighs */
} BA;

static const BA BAL[NALGO] = {
    {3.51f, 1.1f, 0.9f, 1.6f, 0, 5.4f, 0.35f, 8.93f, 0.2f, 0.6f, 2.0f, 5.5f, 0.35f, 0, 0, 0},      /* GLASS */
    {2.0f, 0.55f, 1.8f, 1.0f, 0, 3.0f, 0.22f, 4.0f, 0.12f, 1.0f, 2.0f, 4.5f, 0.3f, 0, 0, 0},       /* SKY */
    {7.0f, 0.9f, 0.6f, 1.8f, 0, 9.2f, 0.3f, 11.7f, 0.2f, 0.5f, 2.0f, 11.0f, 0.8f, 0, 0, 0},        /* GLINT */
    {1.0f, 0.45f, 2.6f, 1.0f, 0, 0.5f, 0.5f, 2.0f, 0.25f, 0.4f, 2.0f, 3.2f, 0.5f, 0, 0, 0},        /* SILK */
    {5.404f, 0.8f, 0.55f, 2.0f, 0, 6.9f, 0.25f, 10.1f, 0.15f, 0.5f, 2.0f, 6.0f, 0.3f, 0, 0.6f, 0}, /* SALT */
    {1.0f, 1.3f, 1.2f, 2.5f, -1, 2.0f, 0.3f, 3.0f, 0.12f, 0.2f, 2.0f, 4.0f, 0.3f, 1.5f, 0, 0},     /* BASS */
    {2.0f, 0.5f, 1.5f, 2.2f, 0, 3.0f, 0.45f, 4.0f, 0.3f, 0.35f, 2.0f, 4.5f, 0.25f, 0, 0, 0},       /* HARP */
    {2.0f, 0.0f, 14.0f, 1.0f, 0, 3.0f, 0.5f, 4.0f, 0.3f, 0.7f, 1.0f, 5.0f, 0.2f, 0, 0, 1},         /* CHOIR */
};

static struct {
    int algo;
    f32 shine, shim, tdep, vib, trate, sr, rise;
    f32 kd[4];                                   /* per-block decay: amplitude, FM index, sparkles, shimmer */
    f32 kz;                                      /* the slink's */
} N;

static void billions_block(const Blk *b)
{
    const BA *a = &BAL[b->algo];
    f32 tau = 0.22f * a->dec * exp2fx(b->k[2] * 4.0f - 1.0f), rate = b->sr / (f32)CTRL;
    N.algo = b->algo;
    N.shine = b->k[0];
    N.shim = b->k[1];
    N.sr = b->sr;
    N.tdep = minf(0.9f, b->k[3] * a->td * 1.1f);
    N.vib = b->k[3] * 0.006f;
    N.trate = a->rate;
    N.rise = onepole_k(0.12f, rate);
    N.kd[0] = 1.0f - onepole_k(tau, rate);
    N.kd[1] = 1.0f - onepole_k(tau * 0.5f, rate);
    N.kd[2] = 1.0f - onepole_k(tau / a->hi, rate);
    N.kd[3] = 1.0f - onepole_k(tau * 1.6f, rate);
    N.kz = 1.0f - onepole_k(0.05f, rate);
}

static void billions_note(Voice *v, const Blk *b)
{
    const BA *a = &BAL[b->algo];
    int i;
    if (!v->u[0]) v->u[0] = 0x51B1A011u + v->idx * 7919u;
    if (!v->u[1]) v->u[1] = 0x9E3779B1u + v->idx * 104729u;
    v->s[0] = v->s[1] = v->s[2] = v->s[4] = 1.0f;
    v->s[3] = 0.0f;                              /* the shimmer arrives late */
    v->s[5] = 1.0f;                              /* the strike */
    v->s[8] = v->s[9] = 0.0f;                    /* the grains */
    v->s[12] = v->r1;                            /* tremolo phase: every note glints its own way */
    v->s[13] = a->zap;
    if (v->env < 0.001f)
        for (i = 0; i < 6; i++)
            v->ph[i] = 0.0f;
}

static void billions_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const BA *a = &BAL[N.algo];
    f32 tph = v->s[12], tinc = N.trate * b->isr, vib = 1.0f + N.vib * tsin(tph);
    f32 f = mtof(v->pitch + b->bend + 12.0f * a->oct + v->s[13]) * b->isr * vib, hz = f * N.sr;
    f32 d[4], w[4], idx = a->idx * (0.25f + 1.5f * N.shine) * VEL_FM(v) * v->s[1];
    f32 shl = a->shim * N.shim * 0.5f * v->s[3] * v->s[4], dsh = 0.002f + 0.004f * tsin(v->age * 0.37f + (f32)v->idx * 0.1f);
    f32 fs = minf(f * a->shr, 0.45f), dA = fs * (1.0f + dsh), dB = fs * (1.0f - dsh), strike = v->s[5];
    f32 sk = 0.25f * (0.2f + N.shine), late = a->formant ? sat(v->age * 2.5f) : 1.0f, gp = 0.0f;
    uint32_t gth = 0;
    int i, j;
    static const f32 GR[4] = {7.0f, 9.3f, 12.1f, 15.7f};
    d[0] = f;
    d[1] = f * a->mr;
    d[2] = f * a->r2;
    d[3] = f * a->r3;
    w[0] = 1.0f;
    w[1] = 0.0f;
    w[2] = a->a2 * (0.2f + 1.3f * N.shine);
    w[3] = a->a3 * (0.2f + 1.3f * N.shine);
    if (a->formant) {                            /* the partials, weighed by two formants that N.shine slides */
        f32 fc = 450.0f + 1000.0f * N.shine;
        for (j = 0; j < 4; j++) {
            f32 fh = hz * (j ? d[j] / f : 1.0f), x1 = (fh - fc) * (1.0f / 380.0f), x2 = (fh - fc * 1.9f) * (1.0f / 500.0f);
            w[j] = 0.15f + 1.0f / (1.0f + x1 * x1) + 0.6f / (1.0f + x2 * x2);
        }
        w[0] *= 0.7f;
    }
    if (a->grain > 0.0f) {
        gp = (25.0f + 300.0f * N.shine) / N.sr;
        gth = (uint32_t)(gp * 16777216.0f);
    }
    for (j = 0; j < 4; j++) {                    /* a partial near half the rate fades out, not cut off */
        d[j] = minf(d[j], 0.45f);
        w[j] *= sat((0.42f - d[j]) * 25.0f);
    }
    if (a->formant) w[1] = w[1] * 0.8f;
    for (i = 0; i < n; i++) {
        f32 x, tr = 1.0f - N.tdep * 0.5f * (1.0f - tsin(tph + 0.25f));
        f32 m = tsin(v->ph[1]);
        x = w[0] * tsin(v->ph[0] + idx * m);
        if (a->formant) x += w[1] * m;
        x += v->s[2] * (w[2] * tsin(v->ph[2]) + w[3] * tsin(v->ph[3]));
        if (shl > 0.0f) x += shl * (tsin(v->ph[4]) + tsin(v->ph[5]));
        if (strike > 0.002f) {
            x += strike * sk * noise_s(&v->u[0]);
            strike *= 0.99f;
        }
        if (gth) {
            uint32_t r = rng_next(&v->u[1]);
            if ((r >> 8) < gth) {                /* a grain: the quieter slot takes it */
                int k = v->s[8] < v->s[9] ? 0 : 1;
                v->s[8 + k] = a->grain * (0.4f + 0.6f * (f32)(r & 255u) * (1.0f / 255.0f));
                v->s[10 + k] = minf(f * GR[(r >> 3) & 3u], 0.4f);
            }
            for (j = 0; j < 2; j++)
                if (v->s[8 + j] > 0.001f) {
                    x += v->s[8 + j] * tsin(v->s[6 + j]);
                    v->s[6 + j] += v->s[10 + j];
                    if (v->s[6 + j] >= 1.0f) v->s[6 + j] -= 1.0f;
                    v->s[8 + j] *= 0.994f;
                } else
                    v->s[8 + j] = 0.0f;
        }
        out[i] = x * tr * v->s[0] * late * 0.5f;
        for (j = 0; j < 4; j++) {
            v->ph[j] += d[j];
            if (v->ph[j] >= 1.0f) v->ph[j] -= 1.0f;
        }
        v->ph[4] += dA;
        if (v->ph[4] >= 1.0f) v->ph[4] -= 1.0f;
        v->ph[5] += dB;
        if (v->ph[5] >= 1.0f) v->ph[5] -= 1.0f;
        tph += tinc;
        if (tph >= 1.0f) tph -= 1.0f;
    }
    v->s[5] = strike;
    v->s[12] = tph;
    v->s[0] *= N.kd[0];
    v->s[1] *= N.kd[1];
    v->s[2] *= N.kd[2];
    v->s[4] *= N.kd[3];
    v->s[3] += (1.0f - v->s[3]) * N.rise;
    v->s[13] *= N.kz;
    for (j = 0; j < 5; j++)
        if (v->s[j] < 1e-7f) v->s[j] = 0.0f;
    if (absf(v->s[13]) < 1e-4f) v->s[13] = 0.0f;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define NPT 96
#define HOR 198.0f                               /* the sea's line */
typedef struct BV {
    f32 rise, size, burst, bspd, wave;
    int shape, maxn;
} BV;
enum { SH_DOT, SH_STAR, SH_RING, SH_STREAK, SH_GLOW, SH_SALT };
static const BV BVL[NALGO] = {
    {26.0f, 1.0f, 14.0f, 1.0f, 1.0f, SH_STAR, NPT},      /* GLASS */
    {16.0f, 1.3f, 12.0f, 0.9f, 0.8f, SH_DOT, NPT},       /* SKY */
    {30.0f, 1.0f, 18.0f, 1.1f, 1.0f, SH_STAR, NPT},      /* GLINT */
    {34.0f, 1.0f, 12.0f, 1.0f, 1.0f, SH_STREAK, 72},     /* SILK */
    {40.0f, 0.7f, 26.0f, 1.2f, 1.2f, SH_SALT, NPT},      /* SALT */
    {12.0f, 2.2f, 8.0f, 0.7f, 1.8f, SH_RING, 42},        /* BASS */
    {24.0f, 1.0f, 10.0f, 1.0f, 1.0f, SH_STREAK, 72},     /* HARP */
    {10.0f, 2.5f, 9.0f, 0.8f, 0.7f, SH_GLOW, 36},        /* CHOIR */
};

typedef struct Pt { f32 x, y, vx, vy, sz, tw, ph, fl; } Pt;
static Pt pts[NPT];
static int inited, cursor;
static uint32_t seen;
static f32 pop, popv, ssz = 1.0f, srise = 20.0f;

static void respawn(Pt *p, uint32_t *r, int scatter, int col)
{
    p->x = rng_f(r) * 240.0f;
    if (col) p->x = 10.0f + 20.0f * (f32)(int)(rng_f(r) * 11.99f);
    p->y = scatter ? rng_f(r) * HOR : HOR + rng_f(r) * 6.0f;
    p->vx = 0.0f;
    p->vy = 0.0f;
    p->sz = 0.5f + rng_f(r);
    p->tw = rng_f(r);
    p->ph = rng_f(r);
    p->fl = 0.0f;
}

static SMALL void billions_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, nd, burst;
    const BV *a = &BVL[algo];
    f32 dt = vis->dt, t = vis->t, shine = vis->k[0], dens = vis->k[1], dec = vis->k[2], sway = vis->k[3];
    f32 sa = 0.25f + 0.75f * absf(2.0f * vis->algo_t - 1.0f), rise, drag, fdec, size, amp, seg;
    f32 px = 0.0f, py = 0.0f;
    uint32_t *r = vis->rng;

    if (vis->fresh || !inited) {
        for (i = 0; i < NPT; i++)
            respawn(&pts[i], r, 1, 0);
        seen = vis->notes;
        pop = popv = 0.0f;
        inited = 1;
    }
    nd = 30 + (int)((f32)(a->maxn - 30) * dens);
    if (nd > NPT) nd = NPT;                      /* (the table is never more than the particles there are) */
    rise = a->rise * (1.25f - 0.8f * dec);
    drag = 3.5f - 2.5f * dec;
    fdec = 4.0f - 3.0f * dec;
    size = a->size * (0.6f + 1.6f * shine);
    srise += (rise - srise) * minf(1.0f, dt * 4.0f);
    ssz += (size - ssz) * minf(1.0f, dt * 4.0f);
    spring_z(&pop, &popv, 0.0f, 16.0f, 0.3f, dt);

    if (vis->notes != seen) {                    /* a note: flare and burst outward from the centre */
        uint32_t k = vis->notes - seen;
        if (k > 3) k = 3;
        seen = vis->notes;
        popv += 2.2f;
        burst = (int)((f32)k * a->burst * (0.7f + 0.6f * shine));
        while (burst-- > 0) {
            Pt *p = &pts[cursor];
            f32 ang = rng_f(r), sp = (40.0f + 90.0f * rng_f(r)) * a->bspd;
            cursor = cursor + 1 < nd ? cursor + 1 : 0;
            p->x = 120.0f + 6.0f * rng_s(r);
            p->y = 112.0f + 6.0f * rng_s(r);
            p->vx = sp * cos_turns(ang);
            p->vy = sp * sin_turns(ang);
            p->sz = 0.8f + rng_f(r);
            p->fl = 1.0f;
        }
    }
    amp = sa * (1.0f + 0.35f * pop);

    for (i = 0; i < NPT; i++) {                  /* motion: always all of them, so the sky is the same wherever the knob is */
        Pt *p = &pts[i];
        f32 tvx = sway * 22.0f * sin_turns(t * 0.13f + p->ph), tvy = -srise * (0.6f + 0.8f * p->sz * 0.5f);
        f32 k = minf(1.0f, dt * drag);
        p->vx += (tvx - p->vx) * k;
        p->vy += (tvy - p->vy) * k;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->fl *= 1.0f - minf(1.0f, dt * fdec);
        p->tw += dt * (0.35f + 0.5f * p->ph + 2.2f * sway);
        if (p->tw >= 1.0f) p->tw -= 1.0f;
        if (p->y < -6.0f || p->x < -8.0f || p->x > 248.0f || p->y > HOR + 14.0f)
            respawn(p, r, 0, algo == 6);
    }
    for (i = 0; i < nd; i++) {
        const Pt *p = &pts[i];
        f32 tw = 0.55f + 0.45f * sin_turns(p->tw), x = p->x, y = p->y;
        f32 al = (0.28f + 0.5f * (p->sz - 0.5f)) * tw * sat((HOR - y) * 0.06f) * sat(y * 0.03f + 0.2f);
        f32 rr = p->sz * ssz * (1.0f + 0.7f * p->fl);
        al = sat(al + p->fl * 0.85f) * amp;
        if (al < 0.04f) continue;
        switch (a->shape) {
        case SH_STAR:
            if (rr > 1.1f) {
                f32 l = rr * 2.4f;
                g_disc(x, y, rr * 0.55f, al);
                g_line(x - l, y, x + l, y, 0.9f, al * 0.75f);
                g_line(x, y - l, x, y + l, 0.9f, al * 0.75f);
                break;
            }
            /* fall through */
        default:
            g_disc(x, y, maxf(0.7f, rr), al);
            break;
        case SH_RING:
            g_ring(x, y, rr + 1.0f, 0.9f, al);
            break;
        case SH_STREAK:
            g_line(x, y, x - p->vx * 0.07f, y - p->vy * 0.09f + 2.0f + rr, maxf(0.9f, rr * 0.7f), minf(1.0f, al * 1.6f));
            break;
        case SH_GLOW:
            g_glow(x, y, rr * 2.2f, al * 0.8f);
            break;
        case SH_SALT:
            g_disc(x, y, 0.85f, minf(1.0f, al * 2.0f));
            break;
        }
    }
    if (pop > 0.03f)                             /* the flare at the heart of it */
        g_glow(120.0f, 112.0f, 18.0f + 26.0f * minf(pop, 1.5f), sat(pop * 0.8f) * sa);

    seg = 15.0f;                                 /* the sea: a slow wave at the horizon, and its echo */
    {
        f32 wa = (1.5f + 5.0f * sway + 4.0f * pop) * a->wave;
        int line;
        for (line = 0; line < 2; line++) {
            f32 x;
            for (x = 0.0f, i = 0; x <= 240.0f; x += seg, i++) {
                f32 y = HOR + (f32)line * 6.0f + wa * (sin_turns(x * 0.006f + t * 0.08f + (f32)line * 0.2f) + 0.5f * sin_turns(x * 0.013f - t * 0.11f));
                if (i) g_line(px, py, x, y, line ? 1.0f : 1.5f, (line ? 0.18f : 0.42f) * sa);
                px = x;
                py = y;
            }
        }
    }
}

const InstDef inst_billions = {
    "BILLIONS",
    {140, 200, 255},
    {"SHINE", "SHIMMR", "DECAY", "SWAY"},
    {"GLASS", "SKY", "GLINT", "SILK", "SALT", "BASS", "HARP", "CHOIR"},
    {{55, 55, 55, 30}, 0, {0, 60, 100, 78}, {0, 55, 0, 0}, {12, 4, 38, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.5f,
    billions_block, billions_note, billions_render, 0, billions_draw,
};
