/* h1 - BELIEVE: inspired by "I Believe" (Caroline Polachek, Desire, I Want to Turn Into You), an uplifting,
 * devotional pop song (the picture and sound are interpretation; the whistle nods to the hook that "Bunny Is a
 * Rider" brings back at its end). Every voice is up to five band-limited saws a few cents apart, a low-pass
 * that opens with the note, two vowel formants drifting slowly (a choir behind the glass), breath, and a bell
 * that sparkles on the attack. One algorithm is a whistle: two sines, a vibrato that arrives late, breath.
 * The picture is a sunburst behind a horizon and a sea of small raised lights (candles, phones) below it.
 *
 *   K1 GLOW    brightness of the tone              the rays and the sun shine harder
 *   K2 LIFT    a scoop up into the note, filter    the sun rises behind the horizon
 *   K3 SPREAD  how far the saws are detuned        the fan of rays opens wider
 *   K4 AIR     breath and bell                     the lights sway, rays flicker
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct BA {
    f32 ns, sine;                                /* oscillators (1..5); 1: sines, not saws (the whistle) */
    f32 det;                                     /* detune, against SPREAD */
    f32 tone;                                    /* the low-pass, Hz, against GLOW */
    f32 vow;                                     /* where the mouth sits: 0 ooh, 1 aah, 2 ee */
    f32 vd;                                      /* vibrato depth, cents */
    f32 bell, br;                                /* bell and breath, against AIR */
    f32 att;                                     /* how slowly it opens */
    f32 pl;                                      /* how far the low-pass closes after the note starts */
    f32 td;                                      /* pulsing, in eighth notes */
    f32 dry;                                     /* the unvoweled part of the mix */
} BA;

static const BA BAL[NALGO] = {
    /*           ns    sine  det   tone     vow   vd    bell  br    att    pl    td    dry */
    /* BELIEVE */ {5.0f, 0.0f, 1.0f, 3200.0f, 1.2f, 8.0f, 0.5f, 0.3f, 0.06f, 0.0f, 0.0f, 0.35f},
    /* HALO    */ {3.0f, 0.0f, 0.6f, 5000.0f, 0.3f, 6.0f, 1.0f, 0.2f, 0.25f, 0.0f, 0.0f, 0.30f},
    /* ANTHEM  */ {5.0f, 0.0f, 1.7f, 4500.0f, 1.0f, 5.0f, 0.3f, 0.15f, 0.03f, 0.0f, 0.0f, 0.45f},
    /* PRAYER  */ {3.0f, 0.0f, 0.8f, 1800.0f, 0.0f, 12.0f, 0.2f, 0.7f, 0.5f, 0.0f, 0.0f, 0.20f},
    /* CANDLE  */ {3.0f, 0.0f, 0.5f, 3600.0f, 1.5f, 4.0f, 1.2f, 0.2f, 0.01f, 0.85f, 0.0f, 0.40f},
    /* WHISTLE */ {2.0f, 1.0f, 0.4f, 6000.0f, 1.0f, 26.0f, 0.15f, 1.0f, 0.12f, 0.0f, 0.0f, 0.75f},
    /* EUPHOR  */ {5.0f, 0.0f, 1.3f, 6500.0f, 1.8f, 4.0f, 0.6f, 0.2f, 0.02f, 0.0f, 0.55f, 0.50f},
    /* VIGIL   */ {3.0f, 0.0f, 0.7f, 1500.0f, 0.2f, 7.0f, 0.4f, 0.4f, 0.4f, 0.3f, 0.0f, 0.25f},
};

static const f32 BLV[NALGO] = {1.0f, 1.4f, 0.95f, 2.3f, 0.95f, 0.25f, 1.05f, 1.85f, 0.0f};   /* the algorithms' levels */

static const f32 BF1[3] = {330.0f, 780.0f, 280.0f};       /* ooh, aah, ee: F1, F2 */
static const f32 BF2[3] = {700.0f, 1150.0f, 2300.0f};
static const f32 BOFF[5] = {0.0f, -1.0f, 1.0f, -0.6f, 0.8f};   /* where the saws stand, in spreads */

static void believe_block(const Blk *b) { (void)b; }

static void believe_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    if (!v->u[0]) v->u[0] = 0xBE11E7E5u + v->idx * 7919u;
    if (v->env < 0.001f) {
        for (i = 0; i < 6; i++)
            v->ph[i] = rng_f(&v->u[0]);
        for (i = 0; i < 7; i++)
            v->s[i] = 0.0f;
    }
}

static void believe_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const BA *a = &BAL[b->algo];
    f32 *s = v->s, age = v->age, glow = b->k[0], lift = b->k[1], spr = b->k[2], air = b->k[3];
    f32 ns = a->ns, fr[5], f, fhz, fb, cut, lpk, nz, bamp, g, dg, tre = 1.0f, sw, pos, f1, f2, g2, gf1, norm, lp = s[4], gg = s[6];
    f32 vph = s[5] + 5.4f * b->isr * (f32)n, cents, spread, fm = 0.4f + 1.0f * glow, lv = BLV[b->algo];
    Svf s1, s2;
    int i, j, ix, nn = (int)ns;

    vph -= (f32)ifloor(vph);
    cents = a->vd * (0.25f + 0.75f * sat(age * 0.8f)) * tsin(vph)
            - 500.0f * lift * lift * exp2fx(-age * 10.0f);             /* the scoop up into the note */
    f = mtof(v->pitch + b->bend + cents * 0.01f) * b->isr;
    fhz = f * b->sr;
    spread = a->det * (2.0f + 38.0f * spr);
    for (j = 0; j < nn; j++)
        fr[j] = minf(f * exp2fx(BOFF[j] * spread * (1.0f / 1200.0f)), 0.45f);
    norm = rsqrtf(ns) * (a->sine > 0.0f ? 0.6f : 0.75f);
    fb = minf(f * 4.01f, 0.45f);
    bamp = a->bell * (0.08f + 0.9f * air) * 0.45f * exp2fx(-age * 3.5f);

    sw = 1.0f - exp2fx(-1.442695f * age / maxf(a->att, 0.005f));
    if (a->td > 0.0f)
        tre = 1.0f - a->td * 0.5f * (1.0f + tsin(b->time * b->bpm * (1.0f / 30.0f)));
    g = sw * tre;
    dg = (g - gg) / (f32)n;

    cut = a->tone * (0.3f + 1.4f * glow) * (1.0f + 3.0f * lift * exp2fx(-age * 4.0f)) * (1.0f - a->pl * (1.0f - exp2fx(-age * 2.5f)));
    lpk = 1.0f - exp2fx(-9.0647f * minf(cut, 14000.0f) * b->isr);
    nz = a->br * (0.02f + 0.55f * air) * (1.0f + 1.5f * (1.0f - sw));

    pos = clampf(a->vow + 0.25f * tsin(age * 0.35f + v->r1), 0.0f, 1.999f);   /* the mouth drifts */
    ix = ifloor(pos);
    f1 = lerpf(BF1[ix], BF1[ix + 1 > 2 ? 2 : ix + 1], pos - (f32)ix);
    f2 = lerpf(BF2[ix], BF2[ix + 1 > 2 ? 2 : ix + 1], pos - (f32)ix);
    f1 = maxf(f1, fhz * 1.1f);
    f2 = maxf(f2, f1 * 1.3f);
    if (a->sine > 0.0f) {                        /* the whistle: a narrow band on its own pitch */
        f1 = fhz;
        f2 = fhz * 2.0f;
    }
    svf_set(&s1, f1, a->sine > 0.0f ? 6.0f : 4.0f, b->isr);
    svf_set(&s2, f2, 6.0f, b->isr);
    gf1 = a->sine > 0.0f ? 0.5f : s1.k * 0.85f;
    g2 = (a->sine > 0.0f ? 0.1f : s2.k * 0.5f) * (0.4f + 0.6f * sw);

    for (i = 0; i < n; i++) {
        f32 x = 0.0f, l1, l2, bp1, bp2, bell;
        for (j = 0; j < nn; j++) {
            if (a->sine > 0.0f)
                x += (j ? 0.6f : 1.0f) * (tsin(v->ph[j]) + 0.35f * glow * tsin(v->ph[j] * 2.0f));
            else
                x += saw_bl(v->ph[j], fr[j]);
            v->ph[j] += fr[j];
            if (v->ph[j] >= 1.0f) v->ph[j] -= 1.0f;
        }
        x = x * norm + nz * noise_s(&v->u[0]);
        lp += lpk * (x - lp);
        SVF_TICK(s1, s, lp, l1, bp1);
        SVF_TICK(s2, s + 2, lp, l2, bp2);
        (void)l1; (void)l2;
        bell = bamp * tsin(v->ph[5]);
        v->ph[5] += fb;
        if (v->ph[5] >= 1.0f) v->ph[5] -= 1.0f;
        gg += dg;
        out[i] = (gg * (fm * (bp1 * gf1 + bp2 * g2) + lp * a->dry) + bell) * lv;
    }
    s[4] = lp;
    s[5] = vph;
    s[6] = g;
    for (i = 0; i < 5; i++)                      /* nothing left to drift into a denormal */
        if (absf(s[i]) < 1e-15f) s[i] = 0.0f;
}

/* ---- picture ---------------------------------------------------------------------------- */
typedef struct PA {
    uint8_t n, ring, tun, flame;                 /* rays, halo rings, tunnel arches, candle flames not phone lights */
    f32 wid, flick;                              /* rays' width, how fast they flicker (AIR: how much) */
} PA;

static const PA PAL[NALGO] = {
    /* BELIEVE */ {13, 1, 0, 0, 1.0f, 0.40f},
    /* HALO    */ {9, 3, 0, 0, 0.7f, 0.25f},
    /* ANTHEM  */ {17, 0, 0, 0, 1.2f, 0.50f},
    /* PRAYER  */ {7, 1, 0, 1, 1.5f, 0.20f},
    /* CANDLE  */ {11, 0, 0, 1, 0.9f, 0.35f},
    /* WHISTLE */ {21, 1, 0, 0, 0.35f, 0.45f},
    /* EUPHOR  */ {15, 2, 0, 0, 1.0f, 1.00f},
    /* VIGIL   */ {8, 0, 3, 1, 1.1f, 0.15f},
};

#define NL 36                                    /* the lights: three rows of twelve */
#define HY 142.0f                                /* the horizon */
static f32 flare[NL], pop, popv, open_, open_v, lift_s = 0.3f;
static uint32_t seen;
static int ready;

static f32 hsh(uint32_t n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return (f32)(n & 0xFFFFu) * (1.0f / 65536.0f); }

/* (hidden) hold one note, alone, for twenty seconds: a call going out. Something comes to see who is calling,
 * has a look, and is gone, and does not come again for ten minutes. */
#define UFO_HOLD 20.0f
#define UFO_AGAIN 600.0f
static f32 ufo, ufo_last = -UFO_AGAIN;
static int ufo_done;

static APART void saucer(const Vis *vis)
{
    f32 t = vis->t, c, x, y, near;
    int i;
    {
        int held = 0;
        f32 age = 0.0f;
        for (i = 0; i < NVOICE; i++)
            if (vis->v[i].on && vis->v[i].gate && !vis->v[i].seq) {
                held++;
                age = vis->v[i].age;
            }
        if (!held)
            ufo_done = 0;
        if (held == 1 && age > UFO_HOLD && !ufo_done && EGGS_ON && t - ufo_last > UFO_AGAIN) {
            ufo_done = 1;
            ufo_last = t;
            ufo = 1.0f;
            eng_cue(CUE_ORBIT);
        }
    }
    if (ufo <= 0.0f)
        return;
    ufo -= vis->dt * 0.19f;
    c = 1.0f - 2.0f * ufo;
    x = 120.0f + 170.0f * c * c * c;
    y = 58.0f + 30.0f * c * c + 2.5f * sin_turns(t * 1.1f);
    near = sat(1.0f - absf(c) * 2.5f);
    if (near > 0.0f)                             /* its light, on whatever is in the middle */
        g_beam(x, y + 5.0f, x, y + 62.0f, 10.0f, 44.0f, 0.4f * near, 0.0f, 1.0f);
    g_mode(G_PAINT);
    g_ellipse(x, y, 21.0f, 6.5f, 0.0f, 0.0f);
    g_disc(x, y - 4.0f, 9.0f, 0.0f);
    g_mode(G_MAX);
    g_arc(x, y - 4.0f, 9.0f, 0.5f, 1.0f, 1.4f, 1.0f);
    g_ellipse(x, y, 21.0f, 6.5f, 1.5f, 1.0f);
    for (i = 0; i < 5; i++)                      /* the lights round its rim, running */
        g_disc(x - 14.0f + 7.0f * (f32)i, y + 1.0f - (i == 0 || i == 4 ? 1.5f : 0.0f), 1.5f, ((int)(t * 9.0f) + i) % 5 ? 0.3f : 1.0f);
}

/* the sea of lights: they sway, and the ones under a note flare */
static APART void crowd(const PA *p, f32 sa, f32 glow, f32 air, f32 t)
{
    int i;
    t = (f32)ifloor(t * 1.0f);                   /* the sway steps, so it costs little on the link */
    for (i = 0; i < NL; i++) {
        int row = i / 12, col = i % 12;
        f32 h = hsh((uint32_t)i * 2654435u + 17u), sc = 0.65f + 0.35f * (f32)row;
        f32 sway = 0.5f * (f32)ifloor(2.0f * sin_turns(t * (0.18f + 0.2f * h) + h * 7.0f) + 0.5f);
        f32 x = ((f32)col + 0.5f + 0.5f * (f32)(row & 1) - 0.25f) * 20.0f + 7.0f * (h - 0.5f) + 1.333f * (f32)ifloor(air * 3.0f + 0.5f) * sway * sc;
        f32 y = HY + 22.0f + 25.0f * (f32)row + 6.0f * h + 2.0f * (0.3f + air) * sc * sin_turns(t * 0.3f + h * 3.0f);
        f32 a = sa * (0.45f + 0.15f * glow + 0.14f * (f32)ifloor(flare[i] * 4.0f));
        if (p->flame) {                          /* a candle: a small teardrop that wavers */
            f32 fl = 1.0f + 0.25f * sin_turns(t * 5.0f + h * 9.0f) * (0.4f + air);
            g_ellipse(x + sway * 0.6f, y - 2.2f * sc, 0.9f * sc, 2.4f * sc * fl * (1.0f + flare[i]), 0.0f, a);
            if (flare[i] > 0.5f) g_glow(x, y - 2.0f * sc, (5.0f + 6.0f * flare[i]) * sc, a * 0.5f);
        } else {                                 /* a phone held up: a lit square and its glow */
            g_rect(x - 0.9f * sc, y - 1.6f * sc, 1.8f * sc, 3.2f * sc, a);
            if (flare[i] > 0.5f) g_glow(x, y - 1.0f, (5.0f + 7.0f * flare[i]) * sc, a * 0.5f);
        }
    }
}

/* the battery: six votive candles at the front, burned down to the level; on USB a flare passes along them */
static APART void votives(const Vis *vis, f32 sa)
{
    f32 q, k;
    int i, at;
    if (vis->batt < 0.0f) return;
    q = 0.125f * (f32)ifloor(vis->batt * 48.0f + 0.5f);
    k = sa * 0.25f * (f32)ifloor(4.0f * batt_blink(vis) + 0.5f);
    at = vis->batt_usb ? (int)(vis->t * 5.0f) % 6 : -1;
    g_mode(G_PAINT);
    g_rect(76.0f, 217.0f, 88.0f, 23.0f, 0.0f);                  /* clear of the crowd */
    g_mode(G_MAX);
    g_line(78.0f, 238.0f, 162.0f, 238.0f, 1.2f, 0.5f * sa);
    for (i = 0; i < 6; i++) {
        f32 x = 85.0f + 14.0f * (f32)i, f = sat(q - (f32)i), h = 2.0f + 8.0f * f, y = 238.0f - h;
        g_rect(x - 3.0f, y, 6.0f, h, (0.3f + 0.35f * f) * sa);
        if (f > 0.0f) g_ellipse(x, y - 4.5f, 2.0f, 2.0f + 2.5f * f, 0.0f, k);
        if (i == at) {
            g_glow(x, y - 4.0f, 11.0f, 0.8f * sa);
            g_disc(x, y - 11.0f, 1.8f, sa);
        }
    }
}

static SMALL void believe_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, nv = 0, nr;
    const PA *p = &PAL[algo];
    f32 dt = vis->dt, t = vis->t, glow = vis->k[0], lift = vis->k[1], spr = vis->k[2], air = vis->k[3];
    f32 sa = 0.125f * (f32)ifloor(8.0f * (0.25f + 0.75f * absf(2.0f * vis->algo_t - 1.0f)) + 0.5f), lev = sat(vis->level * 3.0f);
    f32 cx = 120.0f, cy, fan, ra, len, R, open_q, pop_q;

    if (!ready || vis->fresh) {
        for (i = 0; i < NL; i++)
            flare[i] = 0.0f;
        seen = vis->notes;
        pop = popv = open_ = open_v = ufo = 0.0f;
        ready = 1;
    }
    for (i = 0; i < NVOICE; i++)
        nv += vis->v[i].on && vis->v[i].gate;
    spring_z(&pop, &popv, 0.0f, 16.0f, 0.3f, dt);
    spring_z(&open_, &open_v, sat(0.4f * (f32)(nv - 1)), 3.0f, 0.8f, dt);
    lift_s += (0.2f + 0.8f * lift - lift_s) * minf(1.0f, dt * 3.0f);
    for (i = 0; i < NL; i++)
        flare[i] *= 1.0f - minf(1.0f, dt * 1.7f);
    if (vis->notes != seen) {                    /* a note lights the crowd under its pitch class */
        f32 px = ((f32)(((int)(vis->last_pitch + 0.5f) % 12 + 12) % 12) + 0.5f) * 20.0f;
        seen = vis->notes;
        popv += 3.0f;
        for (i = 0; i < NL; i++) {
            int col = i % 12;
            f32 d = absf(((f32)col + 0.5f) * 20.0f - px) * (1.0f / 45.0f);
            if (d < 1.0f && flare[i] < 1.0f - d) flare[i] = 1.0f - d;
        }
    }

    /* the sun and its rays, from behind the horizon */
    open_q = 0.34f * (f32)ifloor(open_ * 3.0f + 0.5f);   /* what is drawn steps; the spring stays smooth */
    pop_q = 0.25f * (f32)ifloor(pop * 4.0f + 0.5f);
    cy = 6.0f * (f32)ifloor((HY + 8.0f - 34.0f * lift_s - 8.0f * open_q) * (1.0f / 6.0f) + 0.5f);
    fan = clampf(0.10f + 0.28f * spr + 0.12f * open_q, 0.1f, 0.5f);
    ra = sa * (0.2f + 0.1375f * (f32)ifloor(4.0f * glow)) * (1.0f + 0.7f * open_q);
    nr = p->n > 9 ? 9 : p->n;                  /* the fan is capped: fewer beams to draw */
    g_glow(cx, cy, 30.0f + 8.0f * (f32)ifloor(4.0f * glow), sa * (0.6f + 0.4f * glow));
    for (i = 0; i < nr; i++) {
        f32 u = ((f32)i + 0.5f) / (f32)nr, an = 0.75f + fan * (2.0f * u - 1.0f);
        f32 fl = 1.0f - 0.35f * air * 0.5f * (f32)ifloor(2.0f * (0.5f + 0.5f * sin_turns(t * p->flick * (0.5f + hsh((uint32_t)i)) + u * 5.0f)));
        f32 w = p->wid * (2.0f + 1.5f * (f32)ifloor(3.5f * glow)) * (1.0f + 0.6f * open_q);
        len = (i & 1 ? 75.0f : 120.0f) * (0.9f + 0.4f * lift);
        g_beam(cx, cy, cx + len * cos_turns(an), cy + len * sin_turns(an), 2.0f, w, ra * fl, 0.0f, 1.0f);
    }
    R = 24.0f + 22.0f * open_q + 6.0f * pop_q;
    for (i = 0; i < p->ring; i++)                /* halos */
        g_ellipse(cx, cy, R * (1.0f + 0.55f * (f32)i), R * (1.0f + 0.55f * (f32)i) * 0.82f, 1.2f, sa * (0.8f - 0.2f * (f32)i));
    for (i = 0; i < p->tun; i++)                 /* a station tunnel's arches, the light at its end */
        g_arc(cx, HY + 6.0f, 34.0f + 26.0f * (f32)i + 4.0f * (f32)i * (f32)i, 0.5f, 1.0f, 1.4f, sa * (0.8f - 0.17f * (f32)i));
    g_disc(cx, cy, 8.0f + 4.0f * pop_q + (f32)ifloor(3.0f * lev + 0.5f), sa);
    if (pop_q > 0.1f) {                          /* the attack's sparkle */
        len = 14.0f + 40.0f * pop_q;
        g_line(cx - len, cy, cx + len, cy, 1.2f, sa * sat(pop_q));
        g_line(cx, cy - len, cx, cy + len * 0.4f, 1.2f, sa * sat(pop_q));
    }

    /* the ground: the horizon, and the lights */
    g_mode(G_PAINT);
    g_rect(0.0f, HY, 240.0f, 100.0f, 0.0f);
    g_mode(G_MAX);
    g_line(0.0f, HY, 240.0f, HY, 1.2f, sa * (0.45f + 0.4f * glow));
    crowd(p, sa, glow, air, t);
    votives(vis, sa);
    saucer(vis);
}

const InstDef inst_believe = {
    "DEVOTION",
    {255, 236, 170},
    {"GLOW", "LIFT", "SPREAD", "AIR"},
    {"FAITH", "HALO", "ANTHEM", "PRAYER", "CANDLE", "WHISTLE", "RAPTURE", "VIGIL"},
    {{50, 25, 45, 30}, 0, {10, 40, 85, 55}, {0, 55, 0, 0}, {12, 4, 38, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.428f,
    believe_block, believe_note, believe_render, 0, believe_draw,
};
