/* h1 - SUNSET: inspired by "Sunset" (Caroline Polachek, Desire, I Want to Turn Into You): a nylon guitar
 * with a Spanish hand and a Morricone sky. Each voice is up to four delay-line strings (the voice's two ks_line
 * rows, 512 samples to a string, so notes below F2 sound an octave up) plucked in a strum, with a guitar body
 * of two resonances, and on some algorithms hand claps, a spring-like slap echo, or a whistle over it.
 * The picture is a sun sinking behind a horizon, banded like a poster, with strings across the sky that
 * shiver when a note is played.
 *
 *   K1 PLUCK   soft thumb .. hard nail; rings longer       strings thicken and ring on, rays burst from the sun
 *   K2 BODY    the wooden box (and its thump)               the sun swells
 *   K3 STRUM   how many strings the note fires (TREMOLO: the picking rate)   strings across the sky
 *   K4 DUST    echo slaps behind the note, wind in it       heat shimmer and drifting grains
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
#define NSTR 4
#define RING 512                                 /* one string's line: half of a ks_line row */
#define RMASK (RING - 1)
#define IDLE (-4096)                             /* a string's pick counter when it is not being picked */
#define KMAX(v) ((int)((v)->u[0] >> 16))         /* the highest string this note has picked */

enum { E_DOWN, E_UP, E_PICK, E_CLAP, E_END = 255 };
typedef struct SEv {
    f32 t;                                       /* seconds after the note */
    uint8_t kind, ghost;                         /* ghost: an echo, as loud as DUST says */
    f32 a;
} SEv;

typedef struct SAlgo {
    f32 t60, bright, spread, body, drive, wind, whistle, clap, wow, detune;
    f32 pos[NSTR];                               /* where each string is plucked, along its length */
    int8_t vo[NSTR];                             /* semitones: the chord, from the note up */
    uint8_t trem;                                /* picks again and again while the key is down */
    SEv ev[6];
} SAlgo;

#define POS4(p) {p, p, p, p}
static const SAlgo TA[NALGO] = {
    /* NYLON   */ {1.8f, 1.0f, 0.011f, 1.0f, 1.0f, 0.10f, 0.0f, 0.0f, 0.0f, 0.0f, POS4(0.17f), {0, 7, 12, 16}, 0,
                   {{0.0f, E_DOWN, 0, 1.0f}, {0.17f, E_DOWN, 1, 0.5f}, {0, E_END, 0, 0}}},
    /* RASGUEO */ {1.2f, 1.15f, 0.0035f, 0.9f, 1.3f, 0.08f, 0.0f, 0.0f, 0.0f, 0.0f, POS4(0.15f), {0, 7, 12, 15}, 0,
                   {{0.0f, E_DOWN, 0, 1.0f}, {0.115f, E_UP, 0, 0.6f}, {0.23f, E_DOWN, 0, 0.85f}, {0.34f, E_UP, 0, 0.5f},
                    {0.46f, E_DOWN, 1, 0.4f}, {0, E_END, 0, 0}}},
    /* TREMOLO */ {1.4f, 1.05f, 0.0f, 1.0f, 1.0f, 0.12f, 0.0f, 0.0f, 0.0f, 0.0f, POS4(0.2f), {0, -12, 0, 0}, 1,
                   {{0, E_END, 0, 0}}},
    /* WESTERN */ {2.4f, 1.5f, 0.007f, 0.45f, 2.6f, 0.08f, 0.0f, 0.0f, -0.8f, 0.0f, POS4(0.12f), {0, 7, 12, 19}, 0,
                   {{0.0f, E_DOWN, 0, 1.0f}, {0.095f, E_DOWN, 1, 0.6f}, {0.19f, E_DOWN, 1, 0.38f}, {0.285f, E_DOWN, 1, 0.22f},
                    {0, E_END, 0, 0}}},
    /* HARMON  */ {3.0f, 1.2f, 0.018f, 0.6f, 1.0f, 0.10f, 0.0f, 0.0f, 0.0f, 0.0f, {0.5f, 0.3333f, 0.25f, 0.2f}, {-12, -12, -12, -12}, 0,
                   {{0.0f, E_DOWN, 0, 1.0f}, {0.24f, E_DOWN, 1, 0.45f}, {0, E_END, 0, 0}}},
    /* PALMAS  */ {0.35f, 0.9f, 0.005f, 1.5f, 1.2f, 0.06f, 0.0f, 1.0f, 0.0f, 0.0f, POS4(0.17f), {0, 7, 12, 15}, 0,
                   {{0.0f, E_DOWN, 0, 0.75f}, {0.0f, E_CLAP, 0, 1.0f}, {0.19f, E_CLAP, 0, 0.6f}, {0.19f, E_UP, 0, 0.5f},
                    {0.38f, E_CLAP, 1, 0.45f}, {0, E_END, 0, 0}}},
    /* DESERT  */ {4.5f, 0.85f, 0.018f, 0.8f, 1.0f, 0.30f, 0.0f, 0.0f, 0.0f, 0.09f, POS4(0.2f), {0, 7, 14, 19}, 0,
                   {{0.0f, E_DOWN, 0, 0.9f}, {0.28f, E_DOWN, 1, 0.6f}, {0.56f, E_DOWN, 1, 0.4f}, {0.84f, E_DOWN, 1, 0.25f},
                    {0, E_END, 0, 0}}},
    /* WHISTLE */ {1.6f, 1.0f, 0.012f, 1.0f, 1.0f, 0.12f, 0.35f, 0.0f, 0.0f, 0.0f, POS4(0.17f), {0, 7, 12, 16}, 0,
                   {{0.0f, E_DOWN, 0, 0.8f}, {0.2f, E_DOWN, 1, 0.4f}, {0, E_END, 0, 0}}},
};

typedef struct SB {                              /* what block() works out for each algorithm */
    f32 pluck, dust, body, rate, ke, en;
    int nst;
    Svf a, b, c, w;                              /* the box's two resonances, the claps' band, the wind's */
} SB;
static SB S[NALGO];

static void sunset_block(const Blk *b)
{
    const SAlgo *a = &TA[b->algo];
    SB *s = &S[b->algo];
    s->pluck = b->k[0];
    s->dust = b->k[3];
    s->body = 2.2f * b->k[1] * a->body;
    s->nst = a->trem ? 2 : 1 + (int)(b->k[2] * 3.999f);
    s->rate = 6.0f + 14.0f * b->k[2];
    s->ke = lerpf(0.1f, 1.0f, b->k[0] * b->k[0]);            /* the pick's brightness; en makes up its level */
    s->en = sqrtfx((2.0f - s->ke) / s->ke);
    svf_set(&s->a, 98.0f, 6.0f, b->isr);
    svf_set(&s->b, 205.0f, 5.0f, b->isr);
    svf_set(&s->c, 1700.0f, 1.4f, b->isr);
    svf_set(&s->w, 420.0f + 340.0f * sin_turns(b->time * 0.05f), 2.5f, b->isr);
}

static void sunset_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    if (v->env < 0.001f) {                       /* a voice that was quiet starts from silence */
        f32 *l0 = ks_line[v->idx][0], *l1 = ks_line[v->idx][1];
        for (i = 0; i < KS_LEN; i++)
            l0[i] = l1[i] = 0.0f;
        for (i = 0; i < 14; i++)
            v->s[i] = 0.0f;
        v->u[0] = 0;
        v->ph[0] = 0.0f;
    }
    for (i = 0; i < NSTR; i++)
        v->q[i] = (uint32_t)(int32_t)IDLE;
    v->ph[2] = v->ph[3] = v->ph[4] = v->ph[5] = 0.0f;
    v->u[1] = 0xFFFFFFFFu;                       /* no clap yet */
    if (!v->u[2]) v->u[2] = 0x2545F491u + (uint32_t)v->idx * 7919u;
    v->u[2] ^= (uint32_t)v->vel * 2654435761u;
}

/* The strings of a strum start one after another, sp samples apart, the first one now. */
static void strike(Voice *v, int kind, f32 amp, int nst, f32 sp)
{
    int k;
    v->ph[3] = amp * (kind == E_UP ? 0.9f : 1.0f);
    for (k = 0; k < nst; k++) {
        int j = kind == E_UP ? nst - 1 - k : k;
        v->q[k] = (uint32_t)(int32_t)((f32)j * sp);
    }
    if (nst - 1 > KMAX(v))
        v->u[0] = (v->u[0] & 0xFFFFu) | (uint32_t)(nst - 1) << 16;
}

static void sunset_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const SAlgo *a = &TA[b->algo];
    const SB *s = &S[b->algo];
    static const f32 WT[NSTR] = {1.0f, 0.9f, 0.85f, 0.8f};
    f32 g[NSTR], rho[NSTR], fr[NSTR], ea, tnow, sp, wf = 0.0f, wamp = 0.0f, cenv = 0.0f, windg = s->dust * a->wind;
    f32 elp = v->s[13], wph = v->ph[0], bodyk = sat(s->body * 0.4f), p;
    uint32_t Li[NSTR], pk[NSTR], w = v->u[0] & RMASK, seed = v->u[2];
    int i, k, nk = KMAX(v) + 1;

    if (n > CTRL) n = CTRL;
    tnow = v->ph[2] * b->isr;
    sp = a->spread * b->sr * (1.4f - 0.8f * (f32)v->vel * (1.0f / 127.0f));
    ea = s->en * rsqrtf((f32)s->nst) * (0.35f + 0.45f * (f32)v->vel * (1.0f / 127.0f));

    /* what the hand does, and when */
    for (;;) {
        const SEv *e = &a->ev[(int)v->ph[5] < 5 ? (int)v->ph[5] : 5];
        f32 et, amp;
        int kind;
        if (!a->trem && e->kind != E_END && (int)v->ph[5] < 5) {
            et = e->t;
            kind = e->kind;
            amp = e->a * (e->ghost ? sat(s->dust * 1.5f) : 1.0f);
        } else if (a->trem && v->gate) {
            et = v->ph[4];
            kind = E_PICK;
            amp = 0.0f;
        } else
            break;
        if (tnow < et) break;
        if (kind == E_PICK && a->trem) {         /* thumb, then three fingers on the one string */
            int thumb = ((int)v->ph[5] & 3) == 0;
            f32 r = rng_f(&seed);
            v->q[thumb] = 0;
            v->ph[3] = thumb ? 0.9f : 0.5f + 0.3f * r;
            if (thumb && KMAX(v) < 1)
                v->u[0] = (v->u[0] & 0xFFFFu) | 1u << 16;
            v->ph[4] = et + (1.0f / s->rate) * (0.94f + 0.12f * rng_f(&seed));
        } else if (kind == E_CLAP) {
            if (amp > 0.01f) {
                v->u[1] = (uint32_t)v->ph[2];
                v->ph[1] = amp;
            }
        } else if (amp > 0.01f)
            strike(v, kind, amp, s->nst, sp);
        v->ph[5] += 1.0f;
    }
    nk = KMAX(v) + 1;

    /* the strings' tuning, brightness and ring */
    p = v->pitch + b->bend + a->wow * exp2fx(-v->age * 9.0f);
    for (k = 0; k < nk; k++) {
        f32 f = clampf(mtof(p + (f32)a->vo[k] + a->detune * (f32)k), 40.0f, b->sr * 0.3f), t60, L, gg, comp;
        gg = clampf(lerpf(0.2f, 0.85f, s->pluck) * a->bright + f * 0.00012f, 0.12f, 0.95f);
        comp = (1.0f - gg) / gg;
        while (b->sr / f - comp > (f32)(RING - 6))
            f *= 2.0f;
        L = clampf(b->sr / f - comp, 3.0f, (f32)(RING - 6));
        t60 = a->t60 * exp2fx((s->pluck - 0.5f));
        g[k] = gg;
        rho[k] = exp2fx(-9.966f / (t60 * f));
        Li[k] = (uint32_t)L;
        fr[k] = L - (f32)Li[k];
        pk[k] = (uint32_t)clampf(a->pos[k] * L, 1.0f, L - 1.0f);
    }

    if (v->u[1] != 0xFFFFFFFFu) {                /* the claps: three quick hands and a tail, as one envelope */
        f32 tc = (v->ph[2] - (f32)v->u[1]) * b->isr, d;
        int j;
        for (j = 0; j < 3; j++) {
            d = tc - 0.016f * (f32)j;
            if (d >= 0.0f) cenv += exp2fx(-d * 160.0f);
        }
        if (tc > 0.03f) cenv += 0.5f * exp2fx(-(tc - 0.03f) * 26.0f);
        cenv *= v->ph[1] * a->clap * 1.4f;
    }
    if (a->whistle > 0.0f) {                     /* a whistle an octave up, scooping into the note and shaking */
        f32 vib = 0.3f * tsin(v->age * 5.6f) * sat(v->age * 2.0f - 0.5f), glide = 1.4f * exp2fx(-v->age * 8.0f);
        wf = mtof(v->pitch + b->bend + 12.0f + vib - glide) * b->isr;
        wamp = a->whistle * sat((v->age - 0.04f) * 5.0f);
    }

    for (i = 0; i < n; i++) {
        f32 sum = 0.0f, x, y, lpa, bpa, lpb, bpb, lpc, bpc, lpw, bpw;
        for (k = 0; k < nk; k++) {
            f32 *ln = ks_line[v->idx][k >> 1] + ((k & 1) * RING), rd, fb, ex = 0.0f;
            int32_t c = (int32_t)v->q[k];
            uint32_t ix = w - Li[k];
            rd = ln[ix & RMASK];
            rd += (ln[(ix - 1u) & RMASK] - rd) * fr[k];
            v->s[k] += g[k] * (rd - v->s[k]);
            fb = v->s[k] * rho[k];
            if (c > 0)
                v->q[k] = (uint32_t)(c - 1);
            else if (c > -(int32_t)Li[k]) {      /* being picked: a burst of noise as long as the string */
                f32 e = noise_s(&seed) * v->ph[3] * ea * WT[k];
                elp += s->ke * (e - elp);
                ex = elp;
                ln[(w - pk[k]) & RMASK] -= ex;   /* and its mirror a pick's distance back: the comb of where it is plucked */
                v->q[k] = (uint32_t)(c - 1);
            } else
                v->q[k] = (uint32_t)(int32_t)IDLE;
            fb += ex;
            ln[w & RMASK] = fb;
            sum += fb * WT[k];
        }
        w = (w + 1u) & RMASK;
        x = sum;
        SVF_TICK(s->a, &v->s[4], x, lpa, bpa);
        SVF_TICK(s->b, &v->s[6], x, lpb, bpb);
        y = x * (1.0f - 0.2f * bodyk) + s->body * (bpa * s->a.k * 2.0f + bpb * s->b.k * 1.2f);
        if (cenv > 0.0f) {
            SVF_TICK(s->c, &v->s[8], noise_s(&seed), lpc, bpc);
            y += bpc * s->c.k * cenv * 1.3f;
        }
        if (windg > 0.0f) {
            SVF_TICK(s->w, &v->s[10], noise_s(&seed), lpw, bpw);
            y += bpw * s->w.k * windg * 0.9f;
        }
        if (wamp > 0.0f) {
            wph += wf;
            if (wph >= 1.0f) wph -= 1.0f;
            y += wamp * (tsin(wph) + 0.12f * tsin(wph * 2.0f));
        }
        v->s[12] += 0.004f * (y - v->s[12]);     /* a pluck's one-sided start leaves a little offset */
        y -= v->s[12];
        out[i] = softclip(y * a->drive) / a->drive;
    }
    v->s[13] = elp;
    v->ph[0] = wph;
    v->ph[2] += (f32)n;
    v->u[0] = (v->u[0] & 0xFFFF0000u) | w;
    v->u[2] = seed;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define YH 150.0f                                /* the horizon */
#define SX 120.0f

typedef struct PAlgo {
    f32 r, bars, glow, rays;
    uint8_t cacti;
} PAlgo;
static const PAlgo PA[NALGO] = {
    /* NYLON   */ {46.0f, 6.0f, 0.38f, 12.0f, 2},
    /* RASGUEO */ {42.0f, 7.0f, 0.34f, 18.0f, 2},
    /* TREMOLO */ {40.0f, 5.0f, 0.34f, 8.0f, 3},
    /* WESTERN */ {34.0f, 4.0f, 0.5f, 10.0f, 3},
    /* HARMON  */ {44.0f, 8.0f, 0.3f, 10.0f, 1},
    /* PALMAS  */ {44.0f, 6.0f, 0.36f, 8.0f, 2},
    /* DESERT  */ {60.0f, 7.0f, 0.46f, 10.0f, 1},
    /* WHISTLE */ {40.0f, 5.0f, 0.36f, 8.0f, 2},
};

static struct {
    f32 pop, popv, sun, sunv, bar, jit, jitv, hit[NSTR], x[NSTR], xv[NSTR], x2[NSTR], x2v[NSTR], ring[3];
    uint32_t seen;
    int rn;
} D;

static void cactus(f32 x, f32 h)
{
    f32 xy[6], a = h * 0.5f, hh = h * 0.28f;
    int pass;
    for (pass = 0; pass < 2; pass++) {
        f32 w = pass ? 4.0f : 7.0f;
        g_mode(pass ? G_PAINT : G_MAX);
        g_line(x, YH + 1.0f, x, YH - h, w, pass ? 0.0f : 0.3f);
        xy[0] = x; xy[1] = YH - a; xy[2] = x - 8.0f; xy[3] = YH - a; xy[4] = x - 8.0f; xy[5] = YH - a - hh;
        g_poly(xy, 3, 0, w * 0.8f, pass ? 0.0f : 0.3f);
        xy[0] = x; xy[1] = YH - a * 0.7f; xy[2] = x + 8.0f; xy[3] = YH - a * 0.7f; xy[4] = x + 8.0f; xy[5] = YH - a * 0.7f - hh * 1.1f;
        g_poly(xy, 3, 0, w * 0.8f, pass ? 0.0f : 0.3f);
    }
    g_mode(G_MAX);
}

static void mesa(f32 x0, f32 w, f32 h)
{
    f32 xy[8] = {x0, YH + 1.0f, x0 + 7.0f, YH - h, x0 + w - 7.0f, YH - h, x0 + w, YH + 1.0f};
    g_mode(G_MAX);
    g_poly(xy, 4, 0, 1.4f, 0.28f);
    g_mode(G_PAINT);
    g_fill(xy, 4, 0.0f);
    g_mode(G_MAX);
}

static SMALL void sunset_draw(const Vis *vis)
{
    const PAlgo *pa = &PA[vis->algo];
    f32 dt = vis->dt, t = vis->t, pluck = vis->k[0], body = vis->k[1], strum = vis->k[2], dust = vis->k[3];
    f32 act = 0.0f, r, cy, cx, level = sat(vis->level * 3.0f), zeta = lerpf(0.25f, 0.04f, pluck), xy[2 * 25];
    int i, j, nst = vis->algo == 2 ? 2 : 1 + (int)(strum * 3.999f), nb = (int)pa->bars;

    if (vis->fresh) {
        D.seen = vis->notes;
        D.pop = D.popv = 0.0f;
        D.sun = YH + 0.12f * pa->r;
        D.sunv = 0.0f;
        for (i = 0; i < NSTR; i++)
            D.hit[i] = -1.0f, D.x[i] = D.xv[i] = D.x2[i] = D.x2v[i] = 0.0f;
        D.ring[0] = D.ring[1] = D.ring[2] = 1.0f;
    }
    for (i = 0; i < NVOICE; i++)
        if (vis->v[i].on && vis->v[i].env > act)
            act = vis->v[i].env;
    if (vis->notes != D.seen) {                  /* a note: the sun jumps, the strings are picked one after another */
        D.seen = vis->notes;
        D.popv += 3.0f;
        for (i = 0; i < NSTR; i++)
            D.hit[i] = (f32)i * (vis->algo == 1 ? 0.012f : 0.024f);
        D.rn = (D.rn + 1) % 3;
        D.ring[D.rn] = 0.0f;
        D.jitv += 60.0f;
    }
    spring_z(&D.pop, &D.popv, 0.0f, 20.0f, 0.3f, dt);
    spring_z(&D.jit, &D.jitv, 0.0f, 60.0f, 0.05f, dt);
    for (i = 0; i < 3; i++)
        D.ring[i] = minf(1.0f, D.ring[i] + dt * 1.6f);
    D.bar = fractf(D.bar + dt * (0.015f + 0.12f * act));
    r = pa->r * (0.75f + 0.5f * body) * (1.0f + 0.06f * D.pop);
    spring_z(&D.sun, &D.sunv, lerpf(YH + 0.12f * r, YH - 0.5f * r, sat(act * 1.5f)), 2.4f, 0.8f, dt);
    cy = D.sun;
    cx = SX + (vis->algo == 2 ? 2.5f * D.jit : 0.0f);

    /* rays, glow, the sun and the bars cut through it, thicker and further apart as they sink */
    if (D.pop > 0.05f || pluck > 0.6f) {
        f32 ra = sat(D.pop * 0.5f) * (0.35f + 0.5f * pluck);
        for (i = 0; i < (int)pa->rays; i++) {
            f32 an = ((f32)i + 0.5f * vis->algo) / pa->rays, c = cos_turns(an), s = sin_turns(an);
            f32 l0 = r * 1.12f, l1 = r * (1.12f + 0.55f * sat(D.pop * 0.6f) * (0.5f + pluck));
            g_line(cx + c * l0, cy + s * l0, cx + c * l1, cy + s * l1, 1.5f, ra);
        }
    }
    g_glow(cx, cy, r * 2.1f, pa->glow * (0.6f + 0.4f * sat(act * 2.0f + 0.4f)));
    g_disc(cx, cy, r, 0.92f);
    g_mode(G_PAINT);
    for (j = 0; j < nb; j++) {
        f32 u = ((f32)j + D.bar) / (f32)nb, dy = r * (-0.25f + 1.25f * u * u), hh = 1.5f + 9.0f * u * u * u, ch;
        if (dy >= r || dy < -r) continue;
        ch = sqrtfx(r * r - dy * dy);
        g_rect(cx - ch - 1.0f, cy + dy, ch * 2.0f + 2.0f, hh, 0.0f);
    }
    g_mode(G_MAX);

    /* HARMON: the nodes of a harmonic, as rings */
    if (vis->algo == 4) {
        g_ring(cx, cy, r * 0.5f, 1.2f, 0.35f);
        g_ring(cx, cy, r * 0.333f, 1.2f, 0.3f);
    }
    /* PALMAS: the clap's shock rings */
    if (vis->algo == 5)
        for (i = 0; i < 3; i++)
            if (D.ring[i] < 1.0f)
                g_ring(cx, cy, r * 1.1f + 100.0f * ease_out(D.ring[i]), 2.0f, 0.7f * (1.0f - D.ring[i]));

    /* the ground, the sun's reflection broken up on the sand, and what stands on the horizon */
    g_mode(G_PAINT);
    g_rect(0.0f, YH, 240.0f, 240.0f - YH, 0.0f);
    g_mode(G_MAX);
    for (j = 0; j < 7; j++) {
        f32 y = YH + 6.0f + (f32)(j * j) * 1.9f + (f32)j * 4.0f, hw = r * (0.92f - 0.1f * (f32)j) * (1.0f + 0.06f * sin_turns(t * 0.3f + (f32)j * 0.31f));
        if (hw > 2.0f && y < 232.0f)
            g_line(cx - hw, y, cx + hw, y, 1.0f + 0.35f * (f32)j, 0.7f - 0.08f * (f32)j);
    }
    for (j = 0; j < 4; j++) {
        f32 y = YH + 14.0f + (f32)(j * j) * 6.0f + (f32)j * 9.0f;
        g_line(10.0f, y, 230.0f, y, 1.0f, 0.12f);
    }
    mesa(150.0f, 62.0f, 24.0f);
    mesa(206.0f, 40.0f, 13.0f);
    mesa(-8.0f, 46.0f, 17.0f);
    if (pa->cacti > 0) cactus(30.0f, 34.0f);
    if (pa->cacti > 1) cactus(196.0f, 26.0f);
    if (pa->cacti > 2) cactus(70.0f, 18.0f);
    g_line(0.0f, YH, 240.0f, YH, 1.2f, 0.55f);

    /* heat shimmer over the horizon: DUST makes it wider and wilder */
    for (j = 0; j < 3; j++) {
        f32 amp = 0.8f + 3.0f * dust, a = 0.14f + 0.5f * dust, y = YH - 8.0f - 9.0f * (f32)j;
        for (i = 0; i < 12; i++)
            xy[2 * i] = 30.0f + 70.0f * (f32)i / 11.0f + 40.0f * (f32)(j & 1) + 25.0f * sin_turns(t * 0.05f + (f32)j * 0.2f),
            xy[2 * i + 1] = y + amp * sin_turns((f32)i * 0.16f - t * 0.6f + (f32)j * 0.37f);
        g_poly(xy, 12, 0, 1.2f, a);
    }
    if (vis->algo == 6)                          /* DESERT: the wind carries more of it */
        for (j = 0; j < 3; j++) {
            f32 y = YH - 40.0f - 12.0f * (f32)j;
            for (i = 0; i < 12; i++)
                xy[2 * i] = 20.0f + 200.0f * (f32)i / 11.0f, xy[2 * i + 1] = y + 3.0f * sin_turns((f32)i * 0.09f - t * 0.3f + (f32)j);
            g_poly(xy, 12, 0, 1.0f, 0.1f + 0.3f * dust);
        }
    /* grains drifting up out of the heat */
    for (j = 0; j < (int)(dust * 9.0f); j++) {
        f32 h1 = fractf(sin_turns((f32)j * 0.137f + 0.31f) * 43.7f), h2 = fractf(h1 * 17.3f + 0.31f);
        g_disc(h1 * 240.0f, YH - 6.0f - 120.0f * fractf(h2 + t * (0.02f + 0.03f * h1)), 0.9f, 0.45f);
    }
    /* WHISTLE: its thread of sound across the sky, WESTERN: the cinema screen's bars */
    if (vis->algo == 7) {
        f32 amp = 2.0f + 9.0f * level;
        for (i = 0; i < 25; i++)
            xy[2 * i] = 240.0f * (f32)i / 24.0f, xy[2 * i + 1] = 100.0f + amp * sin_turns((f32)i * 0.09f - t * 1.2f);
        g_poly(xy, 25, 0, 1.4f, 0.3f + 0.5f * level);
    }
    if (vis->algo == 3) {
        g_rect(0.0f, 0.0f, 240.0f, 9.0f, 0.4f);
        g_rect(0.0f, 231.0f, 240.0f, 9.0f, 0.4f);
    }

    /* the strings across the sky: each a shape of two springs, picked in order */
    for (i = 0; i < NSTR; i++) {
        f32 y0 = 26.0f + 14.0f * (f32)i, on = i < nst ? 1.0f : 0.0f, a = 0.2f + 0.7f * on;
        if (D.hit[i] > -0.5f) {
            D.hit[i] -= dt;
            if (D.hit[i] <= 0.0f) {
                D.hit[i] = -1.0f;
                D.xv[i] += (vis->algo == 2 ? 360.0f : 640.0f) * (0.5f + 0.6f * pluck) * on;
                D.x2v[i] += 300.0f * on;
            }
        }
        spring_z(&D.x[i], &D.xv[i], 0.0f, 52.0f, zeta, dt);
        spring_z(&D.x2[i], &D.x2v[i], 0.0f, 104.0f, zeta * 1.4f, dt);
        for (j = 0; j < 25; j++) {
            f32 u = (f32)j / 24.0f;
            xy[2 * j] = -6.0f + 252.0f * u;
            xy[2 * j + 1] = y0 + (D.x[i] * sin_turns(u * 0.5f) + D.x2[i] * 0.4f * sin_turns(u));
        }
        g_poly(xy, 25, 0, 1.0f + 1.6f * pluck, a);
        g_disc(2.0f, y0, 2.4f, a);
        g_disc(238.0f, y0, 2.4f, a);
    }
}

const InstDef inst_sunset = {
    "SUNSET",
    {255, 138, 92},
    {"PLUCK", "BODY", "STRUM", "DUST"},
    {"NYLON", "RASGUEO", "TREMOLO", "WESTERN", "HARMON", "PALMAS", "DESERT", "WHISTLE"},
    {{55, 50, 40, 30}, 0, {0, 55, 100, 45}, {0, 55, 0, 0}, {14, 3, 22, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.32f,
    sunset_block, sunset_note, sunset_render, 0, sunset_draw,
};
