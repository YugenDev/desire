/* FEAR: inspired by "Fear, Sex" (Magdalena Bay, Imaginal Disk). A dark, tense drum kit, twelve hits on the
 * twelve notes of the octave (the octave you play in tunes it), with a few dark synth hits among them: a
 * heartbeat kick, a gated snare, metal hats, toms. The picture is the video's winged eye in the sky: its
 * pupil follows the key, a drum blinks it and beats its wings. Below it stands the kit, the red heart on the
 * kick's head (the battery: it is full up to the level, a charge wave runs up it on USB power), and every hit is seen on its own piece: the beater and the head, the snare and its rim, the
 * toms under their sticks, the hats opening and closing; the synth hits shake the sky (HIT waves off the
 * eye, STAB a bolt through it, BOOM a ring from the horizon).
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
    f32 age[NDRUM];                              /* seconds since it was struck */
    f32 blink, hb, flap, flapv, lx, ly;
    f32 heat, tilt;
    f32 shake;
} M;
static uint32_t seen_serial[NVOICE];

SMALL static void hit(int type, f32 v)
{
    f32 s = 0.45f + 0.55f * v;
    M.e[type] = s;
    M.age[type] = 0.0f;
    M.heat += type == HAT || type == OHAT || type == MHAT ? s * 0.3f : s;
    if (type == KICK) M.hb = 1.0f;
    if (type == SNARE || type == HIT || type == STAB || type == BOOM || type == RIM) {
        M.blink = 1.0f;
        M.flapv += 3.0f * s;
    }
    if (type == BOOM) M.hb = 1.0f;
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

/* ---- the kit ---------------------------------------------------------------------------- */
#define ON(t) (M.e[t] > 0.03f)
/* what is drawn moves in a few steps, not every frame: each step is pixels the panel has to be sent */
static f32 lit(int t) { return ON(t) ? (f32)((int)(M.e[t] * 4.0f) + 1) * 0.25f : 0.0f; }
static f32 since(int t) { return (f32)(int)(M.age[t] * 20.0f) * 0.05f; }

/* a stick that has just landed on (x, y), coming from the side dx, and lifts away */
SMALL static void stick(int t, f32 x, f32 y, f32 dx, f32 w)
{
    f32 up = minf(since(t) * 110.0f, 18.0f);
    if (!ON(t)) return;
    g_line(x, y - up, x + dx, y - 16.0f - 8.0f * lit(t) - up * 1.3f, w + 1.0f, 0.5f + 0.5f * lit(t));
    g_disc(x, y - up, 3.0f, 1.0f);
}

/* a drum seen from a little above: the head flexes and fills, a ripple runs out on it */
SMALL static void drum(int t, f32 x, f32 y, f32 rx, f32 ry, f32 depth, f32 w, f32 a)
{
    f32 e = lit(t), p[18], rim = ON(t) ? a + (1.0f - a) * e : a;
    int i;
    for (i = 0; i < 9; i++) {
        f32 ang = (f32)i * (1.0f / 16.0f);
        p[2 * i] = x + cos_turns(ang) * rx;
        p[2 * i + 1] = y + depth + sin_turns(ang) * ry;
    }
    g_poly(p, 9, 0, w, rim);
    g_line(x - rx, y, x - rx, y + depth, w, rim);
    g_line(x + rx, y, x + rx, y + depth, w, rim);
    if (ON(t)) {
        f32 k = 0.3f + 0.6f * minf(1.0f, since(t) * 6.0f);
        g_ellipse(x, y + 4.0f * e, rx - 2.0f, ry - 1.0f, 0.0f, 0.65f * e);
        g_ellipse(x, y + 4.0f * e, rx * k, ry * k, 1.6f, 1.0f);
    }
    g_ellipse(x, y, rx, ry, w + 1.5f * e, rim);
}

/* one cymbal: a bell and two shallow sides; tilt raises the right end; up = -1 turns it over */
SMALL static void cymbal(f32 x, f32 y, f32 hw, f32 up, f32 tilt, f32 w, f32 a)
{
    f32 p[6];
    p[0] = x - hw; p[1] = y + tilt; p[2] = x; p[3] = y - 5.0f * up; p[4] = x + hw; p[5] = y - tilt;
    g_poly(p, 3, 0, w, a);
}

SMALL static void stand(f32 x, f32 y, f32 w, f32 a)
{
    g_line(x, y, x, 224.0f, w, a);
    g_line(x, 218.0f, x - 9.0f, 230.0f, w, a);
    g_line(x, 218.0f, x + 9.0f, 230.0f, w, a);
}

SMALL static void heart_shape(f32 x, f32 y, f32 hr, f32 a)
{
    f32 hp[6];
    g_disc(x - hr * 0.5f, y - 3.0f - hr * 0.2f, hr * 0.55f, a);
    g_disc(x + hr * 0.5f, y - 3.0f - hr * 0.2f, hr * 0.55f, a);
    hp[0] = x - hr; hp[1] = y - 1.0f - hr * 0.2f; hp[2] = x + hr; hp[3] = hp[1]; hp[4] = x; hp[5] = y - 3.0f + hr * 1.05f;
    g_fill(hp, 3, a);
}

/* the heart is the battery: it is full of blood up to the level and faint above it; on USB a wave of charge
 * runs up it */
SMALL static void heart_batt(const Vis *vis, f32 x, f32 y, f32 hr, f32 a)
{
    f32 top, bot, lv, br;
    if (vis->batt < 0.0f) {
        heart_shape(x, y, hr, a);
        return;
    }
    br = batt_blink(vis);
    top = y - 4.0f - hr * 0.75f;
    bot = y - 3.0f + hr * 1.05f;
    lv = (f32)(int)(bot - (bot - top) * sat(vis->batt) + 0.5f);
    heart_shape(x, y, hr, a * br);
    g_mode(G_PAINT);                                 /* what is spent */
    if (lv > top) g_rect(x - hr * 1.15f, top, hr * 2.3f, lv - top, 0.0f);
    g_mode(G_MAX);
    heart_shape(x, y, hr, 0.22f * br);
    if (vis->batt_usb) {
        f32 yb = (f32)(int)(bot - (bot - top) * fractf(vis->t * 0.7f)), ty = y - 1.0f - hr * 0.2f;
        f32 hw = yb > ty ? hr * maxf(0.15f, (bot - yb) / (bot - ty)) : hr * 0.95f;
        g_mode(G_PAINT);
        g_rect(x - hr * 1.15f, yb, hr * 2.3f, 4.0f, 0.0f);
        g_mode(G_MAX);
        g_rect(x - hw, yb + 1.0f, hw * 2.0f, 2.0f, 1.0f);
    }
}

/* the kick, the heart on its head: the beater swings in, the head bulges and ripples */
SMALL static void kick(const Vis *vis, f32 w, f32 a, f32 heart, f32 pulse)
{
    const f32 x = 120.0f, y = 190.0f;
    f32 e = lit(KICK), r = 34.0f + 5.0f * e, hr = 16.0f * (1.0f + 0.3f * pulse), in, bx, by;
    if (ON(KICK))
        g_ring(x, y, r + 4.0f + minf(since(KICK) * 60.0f, 14.0f), 2.0f, e);
    g_ring(x, y, r, w + 1.2f + 2.0f * e, a + (1.0f - a) * e);
    heart_batt(vis, x, y, hr, heart);
    in = ON(KICK) ? maxf(0.0f, 1.0f - since(KICK) * 6.0f) : 0.0f;    /* the beater: back to rest in a sixth of a second */
    bx = 160.0f - 26.0f * in;
    by = 204.0f + 8.0f * in;
    g_line(150.0f, 232.0f, bx, by, w + 0.6f, a + (1.0f - a) * in);
    g_disc(bx, by, 5.0f + 2.0f * in, a + (1.0f - a) * in);
}

/* every piece; a = the kit's ink at rest, heart and pulse for the kick's head */
SMALL static void kit(const Vis *vis, f32 w, f32 a, f32 heart, f32 pulse)
{
    f32 e, gap, tl;
    int i;
    /* the hats: one stand, closed (F#) they clap and chick, open (A#) the top one lifts and shimmers */
    stand(28.0f, 140.0f, 1.4f, 0.6f * a);
    e = lit(OHAT);
    gap = ON(OHAT) ? 8.0f + 14.0f * e : (ON(HAT) ? 1.0f : 6.0f);
    tl = ON(OHAT) ? tsin(since(OHAT) * 14.0f) * 5.0f * e : 0.0f;
    e = maxf(lit(HAT), lit(OHAT));
    cymbal(28.0f, 134.0f - gap * 0.5f, 24.0f, 1.0f, tl, w + 0.4f, a + (1.0f - a) * minf(1.0f, e * 1.5f));
    cymbal(28.0f, 134.0f + gap * 0.5f, 24.0f, -1.0f, 0.0f, w + 0.4f, a + (1.0f - a) * minf(1.0f, e * 1.5f));
    if (ON(HAT))
        for (i = -1; i <= 1; i += 2) {
            f32 x = 28.0f + (f32)i * 28.0f, l = 4.0f + 9.0f * lit(HAT);
            g_line(x, 130.0f, x + (f32)i * l * 0.6f, 130.0f - l, 2.0f, lit(HAT));
            g_line(x, 138.0f, x + (f32)i * l * 0.6f, 138.0f + l, 2.0f, lit(HAT));
        }
    if (ON(OHAT))
        for (i = 0; i < 4; i++) {
            f32 x = 10.0f + (f32)i * 12.0f, y = 112.0f - (f32)(i & 1) * 7.0f - 3.0f * tsin(since(OHAT) * 9.0f + (f32)i * 0.3f);
            g_line(x, y, x + 5.0f, y - 4.0f, 2.0f, lit(OHAT));
        }
    /* the metal cymbal (G#): it swings, and a hard glint */
    stand(212.0f, 130.0f, 1.4f, 0.6f * a);
    e = lit(MHAT);
    tl = ON(MHAT) ? tsin(since(MHAT) * 7.0f) * 9.0f * e : 0.0f;
    cymbal(212.0f, 130.0f, 26.0f, 1.0f, tl, w + 0.4f + 1.5f * e, a + (1.0f - a) * e);
    if (ON(MHAT)) {
        f32 l = 6.0f + 16.0f * e, x = 222.0f, y = 116.0f;
        g_line(x - l, y, x + l, y, 1.6f, 1.0f);
        g_line(x, y - l, x, y + l, 1.6f, 1.0f);
        g_disc(x, y, 2.0f + 3.0f * e, 1.0f);
    }
    /* the toms: two over the kick, the floor tom to the right */
    drum(TOMH, 90.0f, 133.0f, 21.0f, 7.0f, 13.0f, w, a);
    drum(TOMM, 150.0f, 133.0f, 21.0f, 7.0f, 13.0f, w, a);
    drum(TOML, 190.0f, 178.0f, 25.0f, 9.0f, 28.0f, w, a);
    g_line(170.0f, 208.0f, 168.0f, 230.0f, w, a);
    g_line(210.0f, 208.0f, 212.0f, 230.0f, w, a);
    /* the snare (D), its wires buzzing; its rim (C#) */
    stand(52.0f, 196.0f, 1.4f, 0.6f * a);
    drum(SNARE, 52.0f, 176.0f, 25.0f, 9.0f, 13.0f, w, a);
    if (ON(SNARE)) {
        f32 p[18], amp = 5.0f * lit(SNARE) * (((int)(since(SNARE) * 40.0f) & 1) ? -1.0f : 1.0f);
        for (i = 0; i < 9; i++) {
            p[2 * i] = 28.0f + (f32)i * 6.0f;
            p[2 * i + 1] = 200.0f + (i & 1 ? amp : -amp);
        }
        g_poly(p, 9, 0, 1.4f, lit(SNARE));
    }
    e = lit(RIM);
    if (ON(RIM)) {                                     /* the stick laid across, its click off the rim */
        g_ellipse(52.0f, 176.0f, 27.0f, 11.0f, 2.0f + 2.0f * e, minf(1.0f, e * 1.4f));
        g_line(24.0f, 162.0f, 76.0f, 177.0f, w + 1.5f, 1.0f);
        for (i = 0; i < 5; i++) {
            f32 ang = 0.02f + 0.09f * (f32)i, c = cos_turns(ang), s = sin_turns(ang), l = 7.0f + 10.0f * e;
            g_line(77.0f + c * 4.0f, 172.0f - s * 4.0f, 77.0f + c * l, 172.0f - s * l, 2.0f, e);
        }
    }
    kick(vis, w, a, heart, pulse);
    stick(SNARE, 52.0f, 179.0f, -20.0f, w);
    stick(TOMH, 90.0f, 135.0f, -16.0f, w);
    stick(TOMM, 150.0f, 135.0f, 16.0f, w);
    stick(TOML, 190.0f, 181.0f, 20.0f, w);
}

/* the synth hits, in the sky: HIT (D#) waves off the eye, STAB (A) a bolt down through it */
SMALL static void sky(f32 cx, f32 cy)
{
    int i;
    if (ON(HIT)) {
        f32 e = lit(HIT), r = 29.0f + minf(since(HIT) * 40.0f, 9.0f);
        for (i = 0; i < 2; i++) {
            g_arc(cx, cy, r + (f32)i * 10.0f, 0.64f, 0.86f, 2.0f + 2.0f * e, e);
            g_arc(cx, cy, r + (f32)i * 10.0f, 0.14f, 0.36f, 2.0f + 2.0f * e, e);
        }
    }
    if (ON(STAB)) {
        static const int16_t BOLT[14] = {14, 0, -5, 16, 5, 24, -1, 44, 2, 88, -5, 112, 1, 146};
        f32 p[14], e = lit(STAB);
        for (i = 0; i < 7; i++) {
            p[2 * i] = cx + (f32)BOLT[2 * i];
            p[2 * i + 1] = (f32)BOLT[2 * i + 1];
        }
        g_poly(p, 4, 0, 2.0f + 3.0f * e, minf(1.0f, e * 1.5f));
        g_poly(p + 8, 3, 0, 2.0f + 3.0f * e, minf(1.0f, e * 1.5f));
    }
}

SMALL static void fear_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, nf;
    f32 dt = vis->dt, tense = vis->k[0], dark = vis->k[1], bounce = vis->k[2], snap = vis->k[3];
    f32 fade = 0.3f + 0.7f * absf(2.0f * vis->algo_t - 1.0f), w = 1.2f + 1.6f * snap;
    f32 cx = 120.0f, cy = 66.0f, hh, pup, sh = 0.0f, pulse;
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
    for (i = 0; i < NDRUM; i++) {                   /* the open hat and the boom ring on; the rest are short */
        M.e[i] = maxf(0.0f, M.e[i] - dt * (i == OHAT || i == BOOM ? 1.4f : 3.0f));
        M.age[i] = minf(M.age[i] + dt, 4.0f);
    }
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
    if (algo & 1) g_disc(cx, 112.0f, 36.0f, 0.16f * (1.0f - 0.6f * dark) * fade);
    if (algo & 2) g_line(0.0f, 112.0f, 240.0f, 112.0f, 1.0f, 0.3f * (1.0f - 0.6f * dark) * fade);
    if (ON(BOOM)) {                                  /* BOOM (B): the sun flares and a ring goes out over everything */
        g_disc(cx, 112.0f, 36.0f, 0.4f * lit(BOOM));
        g_ring(cx, 112.0f, 40.0f + minf(since(BOOM) * 170.0f, 110.0f), 3.0f + 6.0f * lit(BOOM), lit(BOOM));
    }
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
    sky(cx, cy);
    /* the kit below, the heart on the kick: it beats on the kick and on the beat */
    pulse = (1.0f - vis->beat) * (1.0f - vis->beat) * 0.25f + M.hb * (0.4f + 0.6f * bounce);
    kit(vis, w, 0.55f * (1.0f - 0.3f * dark), 0.85f * (1.0f - 0.5f * dark), pulse);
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
