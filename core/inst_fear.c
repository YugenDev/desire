/* FEAR: inspired by "Fear, Sex" (Magdalena Bay, Imaginal Disk). A dark, tense drum kit, twelve hits on the
 * twelve notes of the octave (the octave you play in tunes it), with a few dark synth hits among them: a
 * heartbeat kick, a gated snare, metal hats, toms. The picture is the video's winged eye in the sky: its
 * pupil follows the key, a drum blinks it and beats its wings, a red heart pulses below it.
 *
 *   C kick (heartbeat)  C# rim  D gated snare  D# dark hit  E F G toms  F# hat  G# metal hat  A stab
 *   A# open hat  B dread boom
 *
 *   K1 TENSE   every drum up, the synth hits open, the bend of the tone     the pupil narrows, the eye opens wide
 *   K2 DARK    a low-pass over everything: bright to muffled                the decor dims, the heart is darker
 *   K3 BOUNCE  the pitch drop, then the hit comes back again and again       the heart beats harder, the wings throw more
 *   K4 SNAP    the click and the bite of each hit                            the strokes thicken
 * Hammered, the table TILTs: the eye shakes and the buzzer goes (the egg). */
#include "internal.h"
#include "dsp.h"

enum { KICK, RIM, SNARE, HIT, TOML, TOMM, HAT, TOMH, MHAT, STAB, OHAT, BOOM, NDRUM };

typedef struct Drum {
    f32 f0, sweep, tsw, tdec, tone;              /* tone: Hz, octaves of drop, its time, decay, level */
    f32 nlev, nfc, ndec;                         /* noise: level, filter Hz, decay */
    f32 syn;                                     /* the dark synth hit's level */
    uint8_t nmode;                               /* 0 low-pass, 1 band-pass, 2 high-pass */
} Drum;

static const Drum DRUMS[NDRUM] = {
    /* f0    sweep  tsw     tdec   tone  nlev   nfc    ndec   syn  mode */
    {50.0f, 2.2f, 0.040f, 0.30f, 1.0f, 0.05f, 1500, 0.010f, 0.0f, 0},   /* kick */
    {700.0f, 0.3f, 0.004f, 0.03f, 0.7f, 0.30f, 5000, 0.015f, 0.0f, 1},  /* rim */
    {190.0f, 0.6f, 0.015f, 0.09f, 0.5f, 0.90f, 4500, 0.16f, 0.0f, 1},   /* gated snare */
    {110.0f, 0.3f, 0.020f, 0.10f, 0.2f, 0.20f, 1200, 0.10f, 1.0f, 0},   /* dark hit */
    {90.0f, 0.9f, 0.050f, 0.28f, 1.0f, 0.05f, 800, 0.03f, 0.0f, 0},     /* low tom */
    {135.0f, 0.8f, 0.045f, 0.22f, 1.0f, 0.05f, 1100, 0.03f, 0.0f, 0},   /* mid tom */
    {1568.0f, 0.0f, 0.010f, 0.03f, 0.0f, 0.80f, 6500, 0.035f, 0.0f, 2},/* hat */
    {200.0f, 0.7f, 0.040f, 0.18f, 1.0f, 0.05f, 1500, 0.03f, 0.0f, 0},   /* high tom */
    {2300.0f, 0.0f, 0.010f, 0.09f, 0.35f, 0.60f, 5500, 0.09f, 0.0f, 2}, /* metal hat */
    {147.0f, 0.2f, 0.020f, 0.12f, 0.1f, 0.10f, 2000, 0.05f, 1.2f, 0},   /* stab */
    {1760.0f, 0.0f, 0.010f, 0.20f, 0.0f, 0.80f, 6500, 0.30f, 0.0f, 2}, /* open hat */
    {40.0f, 1.2f, 0.060f, 0.90f, 0.6f, 0.50f, 7000, 0.80f, 0.5f, 2},    /* dread boom */
};

typedef struct Kit {
    f32 pitch, sweep, dec, noise, fm, p2r, syn, gate, drive;
    uint8_t am;                                  /* 1 tremolo, 2 vibrato */
} Kit;

static const Kit KITS[NALGO] = {
    /* pitch sweep dec   noise fm    p2r    syn   gate   drive am */
    {1.0f, 1.0f, 1.0f, 1.0f, 0.3f, 2.0f, 1.0f, 0.0f, 1.6f, 0},     /* FEAR */
    {1.05f, 0.7f, 0.6f, 1.1f, 0.2f, 2.0f, 0.6f, 0.11f, 2.0f, 0},   /* PULSE: tight, gated */
    {0.7f, 1.5f, 1.4f, 0.5f, 0.1f, 1.5f, 0.5f, 0.0f, 1.4f, 0},     /* HEART: deep */
    {0.6f, 1.1f, 2.0f, 0.7f, 0.5f, 1.5f, 1.6f, 0.0f, 1.8f, 0},     /* DREAD: slow, low */
    {1.5f, 0.8f, 0.5f, 1.2f, 1.2f, 2.5f, 0.8f, 0.0f, 2.2f, 0},     /* NERVE: high, jittery */
    {1.2f, 0.5f, 1.0f, 1.3f, 0.8f, 3.37f, 0.5f, 0.0f, 1.5f, 1},    /* SHIVER: metal, trembling */
    {1.0f, 0.9f, 1.2f, 0.6f, 2.2f, 3.5f, 1.0f, 0.0f, 1.3f, 0},     /* EYE: bell-like */
    {0.9f, 1.2f, 1.1f, 0.9f, 1.0f, 2.0f, 0.9f, 0.2f, 3.0f, 2},     /* TREMBLE: wavering */
};

/* each algorithm's output level: the twelve hits' loudness over their first 0.4 s, evened out to within a dB or so */
static const f32 LVL[NALGO] = {1.0f, 1.06f, 1.04f, 0.80f, 1.08f, 1.45f, 1.08f, 0.70f};

static struct { int algo; f32 tune, tense, dark, bounce, snap, gap; } K;

static void fear_block(const Blk *b)
{
    K.algo = b->algo & 7;
    K.tense = b->k[0];
    K.tune = (b->k[0] - 0.5f) * 12.0f;
    K.dark = b->k[1];
    K.bounce = b->k[2];
    K.snap = b->k[3];
    K.gap = b->sr * 7.5f / clampf(b->bpm, 30.0f, 300.0f);    /* a thirty-second note, in samples */
}

static void fear_note(Voice *v, const Blk *b)
{
    int i, type = v->note % 12;
    (void)b;
    if (!v->u[0]) v->u[0] = 0x2FEA5u + v->idx * 977u;
    v->s[8] = (f32)type;
    v->s[4] = v->s[5] = v->s[7] = v->s[9] = 1.0f;    /* tone, noise, pitch drop, synth */
    v->s[2] = 1.0f;                                  /* the click */
    v->s[0] = v->s[1] = v->s[3] = 0.0f;
    {                                                /* how loud it comes back the next time: nothing up to 30, then a first soft echo that grows evenly */
        f32 u = maxf(0.0f, K.bounce - 0.3f) * (1.0f / 0.7f);
        v->s[6] = u > 0.0f ? 0.05f + 0.7f * u * (0.4f + 0.6f * u) : 0.0f;
    }
    v->s[10] = 0.0f;
    for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
    v->u[1] = 0;
    v->q[0] = (uint32_t)K.gap;
    v->q[1] = (uint32_t)K.gap;
    v->pan = clampf(((f32)type - 5.5f) * 0.1f, -0.55f, 0.55f);
}

static void fear_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int type = (int)v->s[8], i;
    const Drum *d = &DRUMS[type >= 0 && type < NDRUM ? type : 0];
    const Kit *k = &KITS[K.algo];
    Svf fn, fs;
    f32 oct = ((f32)v->note - 60.0f - (f32)type) * (1.0f / 12.0f);
    f32 semis = K.tune + oct * 5.0f + b->bend + (K.algo == 4 ? (v->r1 - 0.5f) * 10.0f : 0.0f);
    f32 f0 = d->f0 * k->pitch * exp2fx(semis * (1.0f / 12.0f)), dec = k->dec;
    f32 sweep = d->sweep * k->sweep * (0.35f + 1.3f * K.bounce);
    f32 kt = 1.0f - onepole_k(d->tdec * dec, b->sr), kn = 1.0f - onepole_k(d->ndec * dec, b->sr);
    f32 ks = 1.0f - onepole_k(d->tsw, b->sr), kc = 1.0f - onepole_k(0.002f, b->sr);
    f32 ksy = 1.0f - onepole_k(d->tdec * dec * 2.5f + 0.05f, b->sr);
    f32 at = v->s[4], an = v->s[5], back = v->s[6], sw = v->s[7], se = v->s[9], cl = v->s[2], lp = v->s[3], lph = v->s[10];
    f32 ph = v->ph[0], ph2 = v->ph[1], fmi = k->fm * (0.5f + K.tense), nlev = d->nlev * k->noise, sy = d->syn * k->syn;
    f32 fc = 16000.0f * exp2fx(-K.dark * (type == HAT || type == MHAT || type == OHAT ? 2.2f : 5.5f)), ka = onepole_k(0.159f / fc, b->sr), f = 0.0f;
    f32 click = K.snap * 0.8f * (1.0f + 1.5f * K.snap), gate = k->gate * b->sr;
    f32 lvl = LVL[K.algo], drv = k->drive * (0.85f + 1.2f * K.snap);
    int gated = (type == SNARE || type == HIT) && gate > 0.0f;
    svf_set(&fn, minf(d->nfc * exp2fx(semis * (1.0f / 24.0f)), 14000.0f), 0.9f, b->isr);
    svf_set(&fs, 150.0f + (600.0f + 5000.0f * K.tense) * se, 1.5f, b->isr);

    for (i = 0; i < n; i++) {
        f32 x = 0.0f, nz, lo, bp, nf;
        if (back > 0.04f && v->u[1] >= v->q[0]) {        /* BOUNCE: it lands again, sooner and softer */
            at += back;                                  /* (struck again on top of what is left, never cut down to it) */
            an += back;
            se += back;
            sw = 0.5f;
            back *= 0.62f;
            v->q[1] = (v->q[1] * 3u) >> 2;
            if (v->q[1] < 400u) back = 0.0f;
            v->q[0] += v->q[1];
        }
        if ((i & 7) == 0) {
            f = minf(f0 * exp2fx(sweep * sw), 11000.0f) * b->isr;
            if (k->am == 2) f *= 1.0f + 0.04f * tsin(lph * 0.4f);
        }
        lph += 13.0f * b->isr;
        if (lph > 64.0f) lph -= 64.0f;
        if (d->tone > 0.0f) {
            ph += f;
            if (ph >= 1.0f) ph -= 1.0f;
            ph2 += f * k->p2r;
            if (ph2 >= 1.0f) ph2 -= (f32)(int)ph2;
            x = d->tone * at * tsin(ph + fmi * 0.16f * at * tsin(ph2));
            at *= kt;
        }
        sw *= ks;
        nz = noise_s(&v->u[0]);
        if (nlev > 0.0f) {
            SVF_TICK(fn, &v->s[0], nz, lo, bp);
            nf = d->nmode == 0 ? lo : (d->nmode == 1 ? bp * 1.4f : nz - lo - bp * fn.k);
            x += nlev * an * nf;
            an *= kn;
            if (gated && v->u[1] > (uint32_t)gate) an *= 0.9f;
        }
        if (sy > 0.0f) {                                 /* a dark synth hit: two saws, a low-pass that closes */
            f32 sx, l2, b2;
            v->ph[2] += f * 2.0f;
            if (v->ph[2] >= 1.0f) v->ph[2] -= 1.0f;
            v->ph[3] += f * 2.014f;
            if (v->ph[3] >= 1.0f) v->ph[3] -= 1.0f;
            sx = saw_bl(v->ph[2], f * 2.0f) + saw_bl(v->ph[3], f * 2.014f);
            SVF_TICK(fs, &v->ph[4], sx, l2, b2);
            x += sy * se * l2 * 0.5f;
            se *= ksy;
        }
        x += click * cl * nz;
        cl *= kc;
        v->u[1]++;
        if (k->am == 1) x *= 0.55f + 0.45f * tsin(lph * 0.5f);
        x = softclip(x * drv);
        lp += ka * (x - lp);
        out[i] = lp * lvl;
    }
    v->s[2] = cl; v->s[3] = lp; v->s[4] = at; v->s[5] = an; v->s[6] = back; v->s[7] = sw; v->s[9] = se; v->s[10] = lph;
    v->ph[0] = ph; v->ph[1] = ph2;
}

/* ---- picture ---------------------------------------------------------------------------- */
static struct {
    f32 e[NDRUM];                                /* each drum's flash */
    f32 blink, hb, flap, flapv, lx, ly;
    f32 heat, tilt;
    f32 shake;
} M;
static uint32_t seen_serial[NVOICE];

SMALL static void hit(int type, f32 v)
{
    f32 s = 0.45f + 0.55f * v;
    M.e[type] = s;
    M.heat += type == HAT || type == OHAT || type == MHAT ? s * 0.3f : s;
    if (type == KICK) M.hb = 1.0f;
    if (type == SNARE || type == HIT || type == STAB || type == BOOM || type == RIM) {
        M.blink = 1.0f;
        M.flapv += 3.0f * s;
    }
    if (type == BOOM) M.hb = 1.0f;
}

/* small flat shapes: the hit's flash, a triangle or a diamond */
SMALL static void shape(int i, f32 x, f32 y, f32 r, f32 a, f32 w)
{
    f32 p[8];
    if (i & 1) {
        p[0] = x; p[1] = y - r; p[2] = x + r; p[3] = y; p[4] = x; p[5] = y + r; p[6] = x - r; p[7] = y;
        g_poly(p, 4, 1, w, a);
    } else {
        p[0] = x; p[1] = y - r; p[2] = x + r; p[3] = y + r * 0.8f; p[4] = x - r; p[5] = y + r * 0.8f;
        g_poly(p, 3, 1, w, a);
    }
}

/* the winged eye: n feathers a side fanning from the eye's corners */
SMALL static void wings(f32 cx, f32 cy, int n, f32 spread, f32 len, f32 flap, f32 w, f32 a)
{
    int i, s;
    for (s = -1; s <= 1; s += 2)
        for (i = 0; i < n; i++) {
            f32 u = (f32)i / (f32)(n - 1), ang = 0.02f + spread * u + flap * (0.4f + u), l = len * (1.0f - 0.45f * u);
            f32 x0 = cx + (f32)s * 34.0f;
            g_line(x0, cy, x0 + (f32)s * cos_turns(ang) * l, cy - sin_turns(ang) * l, w, a * (1.0f - 0.35f * u));
        }
}

static const uint8_t SPOT[NDRUM][2] = {
    {120, 205}, {24, 30}, {216, 30}, {24, 150}, {216, 150}, {70, 20}, {170, 20}, {24, 100}, {216, 100}, {50, 170}, {190, 170}, {120, 228},
};

SMALL static void fear_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, nf;
    f32 dt = vis->dt, tense = vis->k[0], dark = vis->k[1], bounce = vis->k[2], snap = vis->k[3];
    f32 fade = 0.3f + 0.7f * absf(2.0f * vis->algo_t - 1.0f), w = 1.2f + 1.6f * snap;
    f32 cx = 120.0f, cy = 78.0f, hh, pup, sh = 0.0f, hr, pulse;
    f32 eye[64], tx, ty;
    static const uint8_t NF[NALGO] = {5, 4, 3, 7, 4, 6, 5, 6};
    static const uint8_t SPR[NALGO] = {5, 3, 6, 9, 2, 8, 4, 7};     /* tenths of a turn */

    if (vis->fresh) {
        for (i = 0; i < (int)sizeof M; i++) ((uint8_t *)&M)[i] = 0;
        for (i = 0; i < NVOICE; i++) seen_serial[i] = vis->v[i].serial;
    }
    for (i = 0; i < NVOICE; i++)
        if (vis->v[i].serial != seen_serial[i]) {
            f32 heat = M.heat;
            seen_serial[i] = vis->v[i].serial;
            hit(vis->v[i].note % 12, (f32)vis->v[i].vel * (1.0f / 127.0f));
            if (vis->v[i].seq) M.heat = heat;        /* (a loop going round plays the table, and does not tilt it) */
        }
    for (i = 0; i < NDRUM; i++) M.e[i] = maxf(0.0f, M.e[i] - dt * 3.0f);
    M.blink = maxf(0.0f, M.blink - dt * 4.0f);
    M.hb = maxf(0.0f, M.hb - dt * 5.0f);
    M.flap += M.flapv * dt;
    M.flapv += (-M.flap * 120.0f - M.flapv * 7.0f) * dt;
    M.flap = clampf(M.flap, -0.25f, 0.25f);
    M.heat = maxf(0.0f, M.heat - M.heat * 0.9f * dt);
    if (M.tilt > 0.0f)
        M.tilt -= dt;
    else if (M.heat > 24.0f && EGGS_ON) {            /* hammered: TILT */
        M.tilt = 1.5f;
        M.heat = 0.0f;
        eng_cue(CUE_TILT);
    }
    if (M.tilt > 0.0f && fractf(M.tilt * 6.0f) > 0.5f) sh = 4.0f;
    tx = clampf((vis->hand_pitch - 60.0f) * (1.0f / 24.0f), -1.0f, 1.0f) * 14.0f;
    ty = clampf(vis->hand_pitch - 60.0f, -12.0f, 12.0f) * 0.1f * (vis->notes & 1u ? 1.0f : -1.0f);
    M.lx += (tx - M.lx) * minf(1.0f, dt * 9.0f);
    M.ly += (ty - M.ly) * minf(1.0f, dt * 9.0f);

    g_origin(sh, 0.0f);
    /* the sky: a red sun, a horizon, stars, by algorithm */
    if (algo & 1) g_disc(cx, 150.0f, 46.0f, 0.16f * (1.0f - 0.6f * dark) * fade);
    if (algo & 2) g_line(0.0f, 140.0f, 240.0f, 140.0f, 1.0f, 0.3f * (1.0f - 0.6f * dark) * fade);
    if (algo & 4)
        for (i = 0; i < 6; i++)
            g_disc((f32)(30 + i * 36 + (i & 1) * 12), (f32)(40 + (i * 53) % 90), 1.2f, 0.4f * fade);

    /* the wings, and the eye */
    nf = NF[algo & 7];
    wings(cx, cy, nf, (f32)SPR[algo & 7] * 0.03f, 62.0f + 20.0f * bounce, M.flap * (0.5f + bounce), w + 0.8f, 0.8f * fade);
    hh = (14.0f + 8.0f * tense) * (1.0f - 0.92f * M.blink);
    for (i = 0; i < 16; i++) {                       /* the almond: the upper lid, then the lower one back */
        f32 u = (f32)i * (1.0f / 15.0f) * 2.0f - 1.0f, y = hh * (1.0f - u * u);
        eye[2 * i] = eye[2 * (31 - i)] = cx + u * 34.0f;
        eye[2 * i + 1] = cy - y;
        eye[2 * (31 - i) + 1] = cy + y;
    }
    g_poly(eye, 32, 1, w, 1.0f);
    if (M.blink < 0.5f) {
        pup = 7.0f - 3.5f * tense + 2.0f * M.e[SNARE];
        g_ring(cx + M.lx, cy + M.ly, 12.0f + 2.0f * M.e[SNARE], w, 0.9f);
        g_disc(cx + M.lx, cy + M.ly, maxf(pup, 2.0f), 1.0f);
    }
    /* the heart below: it beats on the kick and on the beat */
    pulse = (1.0f - vis->beat) * (1.0f - vis->beat) * 0.25f + M.hb * (0.4f + 0.6f * bounce);
    hr = 20.0f * (1.0f + 0.3f * pulse);
    {
        f32 hp[6], a = 0.85f * (1.0f - 0.5f * dark);
        g_disc(cx - hr * 0.5f, 170.0f - hr * 0.2f, hr * 0.55f, a);
        g_disc(cx + hr * 0.5f, 170.0f - hr * 0.2f, hr * 0.55f, a);
        hp[0] = cx - hr * 1.0f; hp[1] = 172.0f - hr * 0.2f; hp[2] = cx + hr * 1.0f; hp[3] = hp[1]; hp[4] = cx; hp[5] = 170.0f + hr * 1.05f;
        g_fill(hp, 3, a);
    }
    /* the hits flash small shapes about the eye */
    for (i = 0; i < NDRUM; i++)
        if (M.e[i] > 0.03f)
            shape(i, (f32)SPOT[i][0], (f32)SPOT[i][1], 4.0f + 8.0f * M.e[i], M.e[i], w);
    g_origin(0.0f, 0.0f);
    if (M.tilt > 0.0f && fractf(M.tilt * 5.0f) > 0.4f)
        g_text(120.0f, 104.0f, "TILT", 18.0f, 2.6f, 1.0f, 1);
}

const InstDef inst_fear = {
    "TREMOR",
    {255, 50, 90},
    {"TENSE", "DARK", "BOUNCE", "SNAP"},
    {"PANIC", "PULSE", "HEART", "DREAD", "NERVE", "SHIVER", "EYE", "TREMBLE"},
    {{50, 50, 30, 15}, 0, {0, 50, 100, 75}, {0, 55, 0, 0}, {0, 3, 10, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.26f,
    fear_block, fear_note, fear_render, 0, fear_draw,
};
