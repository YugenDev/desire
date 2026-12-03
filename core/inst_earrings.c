/* EARRINGS: inspired by Malcolm Todd, "Sweet Boy" (2024). Facts used: warm, nostalgic indie pop / R&B built on
 * clean melodic guitar, a grooving round bass, retro keys and soft, understated percussion; layered, harmonized
 * vocals with fuzz; a psychedelic collage in "Earrings" and acoustic loops in "Sweet Boy". Inferred, not named
 * by the sources: chorus on the guitar, a Rhodes-like piano, tape saturation.
 * Algorithms are named for tracks (Earrings, Sweet Boy, Pillow, Rodrick Rules, Ladygirl, Sore Throat, Thailand,
 * Art House). Sound: up to four delay-line strings per voice (the voice's two ks_line rows, 512 samples to a string, so notes
 * below F2 sound an octave up) fingerpicked or strummed, with a guitar body of two resonances; two algorithms
 * are FM tones instead (an electric piano, a round bass).
 * Picture: a sunny bedroom (window, a patch of light on the floor, a generic head-and-shoulders), a hoop earring
 * on a thread that swings and glints at every note, and the guitar's strings along the bottom.
 *
 *   K1 PLUCK  soft thumb .. hard nail (keys: bark); rings longer   strings thicken, the glint grows
 *   K2 WARM   the wooden box (keys: tremolo and a darker tone)       the sun and the patch of light
 *   K3 PICK   how many strings the note fires, one by one            strings across the bottom
 *   K4 TAPE   flutter, saturation, echoes of the strum               the earring swings wider
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
#define NSTR 4
#define RING 512                                 /* one string's line: half of a ks_line row */
#define RMASK (RING - 1)
#define IDLE (-4096)                             /* a string's pick counter when it is not being picked */
#define KMAX(v) ((int)((v)->u[0] >> 16))         /* the highest string this note has picked */

enum { E_DOWN, E_UP, E_END = 255 };
typedef struct SEv {
    f32 t;                                       /* seconds after the note */
    uint8_t kind, ghost;                         /* ghost: an echo, as loud as TAPE says */
    f32 a;
} SEv;

typedef struct EAlgo {
    f32 t60, bright, spread, body, drive, wow, bell, det, lv;
    f32 pos;                                     /* where the strings are plucked, along their length */
    int8_t vo[NSTR];                             /* semitones: the chord, from the note up */
    uint8_t keys;                                /* 0 strings, 1 electric piano, 2 bass (FM) */
    f32 bark, fmr;                               /* keys: FM index, modulator ratio */
    SEv ev[6];
} EAlgo;

static const EAlgo TA[NALGO] = {
    /* EARRING */ {2.2f, 1.0f, 0.085f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.17f, {0, 7, 11, 16}, 0, 0, 0,
                   {{0.0f, E_DOWN, 0, 1.0f}, {0.4f, E_UP, 1, 0.4f}, {0, E_END, 0, 0}}},
    /* SWEET   */ {1.4f, 1.1f, 0.012f, 1.2f, 1.1f, 0.0f, 0.0f, 0.0f, 1.7f, 0.15f, {0, 7, 12, 16}, 0, 0, 0,
                   {{0.0f, E_DOWN, 0, 1.0f}, {0.14f, E_UP, 0, 0.5f}, {0.28f, E_DOWN, 0, 0.7f}, {0.42f, E_UP, 1, 0.45f},
                    {0.56f, E_DOWN, 1, 0.3f}, {0, E_END, 0, 0}}},
    /* PILLOW  */ {2.8f, 1.1f, 0.03f, 0.6f, 1.0f, 0.1f, 0.0f, 0.12f, 1.7f, 0.2f, {0, 0, 7, 12}, 0, 0, 0,
                   {{0.0f, E_DOWN, 0, 1.0f}, {0.22f, E_UP, 1, 0.45f}, {0, E_END, 0, 0}}},
    /* RODRICK */ {2.0f, 1.0f, 0.02f, 0.5f, 1.2f, 0.0f, 0.0f, 0.0f, 1.15f, 0.0f, {0, 7, 11, 16}, 1, 2.2f, 1.0f,
                   {{0.0f, E_DOWN, 0, 1.0f}, {0.3f, E_DOWN, 1, 0.35f}, {0, E_END, 0, 0}}},
    /* LADY    */ {0.9f, 1.0f, 0.0f, 0.0f, 1.3f, 0.0f, 0.0f, 0.0f, 1.15f, 0.0f, {-12, -24, -5, 0}, 2, 1.1f, 2.0f,
                   {{0.0f, E_DOWN, 0, 1.0f}, {0.19f, E_DOWN, 1, 0.5f}, {0.375f, E_DOWN, 0, 0.75f}, {0, E_END, 0, 0}}},
    /* SORE    */ {1.8f, 1.4f, 0.006f, 0.7f, 5.0f, 0.0f, 0.0f, 0.0f, 2.5f, 0.12f, {0, 4, 7, 12}, 0, 0, 0,
                   {{0.0f, E_DOWN, 0, 1.0f}, {0.12f, E_UP, 1, 0.3f}, {0, E_END, 0, 0}}},
    /* THAI    */ {3.0f, 0.7f, 0.02f, 0.9f, 1.4f, 0.35f, 0.0f, 0.0f, 2.2f, 0.2f, {0, 7, 12, 19}, 0, 0, 0,
                   {{0.0f, E_DOWN, 0, 1.0f}, {0.3f, E_DOWN, 1, 0.5f}, {0.6f, E_DOWN, 1, 0.3f}, {0.9f, E_DOWN, 1, 0.2f},
                    {0, E_END, 0, 0}}},
    /* ART     */ {2.4f, 1.0f, 0.015f, 0.8f, 1.1f, 0.2f, 0.5f, 0.07f, 1.5f, 0.17f, {0, 5, 12, 17}, 0, 0, 0,
                   {{0.0f, E_DOWN, 0, 0.9f}, {0.25f, E_UP, 1, 0.5f}, {0.5f, E_DOWN, 1, 0.3f}, {0, E_END, 0, 0}}},
};

typedef struct EB {                              /* what block() works out for each algorithm */
    f32 pluck, tape, body, ke, en, dr, rd, kc, trem;
    int nst;
    Svf a, b;                                    /* the box's two resonances */
} EB;
static EB S[NALGO];

static void earrings_block(const Blk *b)
{
    const EAlgo *a = &TA[b->algo];
    EB *s = &S[b->algo];
    s->pluck = b->k[0];
    s->tape = b->k[3];
    s->body = 2.2f * b->k[1] * a->body;
    s->nst = 1 + (int)(b->k[2] * 3.999f);
    s->ke = lerpf(0.1f, 1.0f, b->k[0] * b->k[0]);            /* the pick's brightness; en makes up its level */
    s->en = sqrtfx((2.0f - s->ke) / s->ke);
    s->dr = a->drive * (1.0f + 1.5f * b->k[3]);
    s->rd = a->lv / (1.0f + 0.6f * (s->dr - 1.0f));
    s->kc = 0.06f + 0.9f * (1.0f - b->k[1]) * (1.0f - b->k[1]);   /* the keys' tone: one pole, darker with WARM */
    s->trem = a->body * b->k[1] * 0.6f;
    svf_set(&s->a, 98.0f, 6.0f, b->isr);
    svf_set(&s->b, 205.0f, 5.0f, b->isr);
}

static void earrings_note(Voice *v, const Blk *b)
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
    v->ph[1] = v->ph[2] = v->ph[3] = v->ph[4] = v->ph[5] = 0.0f;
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

static const f32 WT[NSTR] = {1.0f, 0.9f, 0.85f, 0.8f};

/* the electric piano and the bass: one FM pair a tone, struck when its counter runs out */
static void keys_render(Voice *v, const Blk *b, const EAlgo *a, const EB *s, f32 *out, int n, f32 p, int nk)
{
    f32 fk[NSTR], dk, idx, lp = v->s[12], tr = 1.0f - s->trem * (0.5f + 0.5f * tsin(v->age * 5.2f)), t60;
    int i, k;
    for (k = 0; k < nk; k++)
        fk[k] = clampf(mtof(p + (f32)a->vo[k]), 20.0f, b->sr * 0.3f) * b->isr;
    t60 = a->t60 * exp2fx(s->pluck - 0.5f);
    dk = exp2fx(-9.966f * b->isr / t60);
    idx = a->bark * (0.3f + 1.4f * s->pluck) * VEL_FM(v);
    for (i = 0; i < n; i++) {
        f32 y = 0.0f;
        for (k = 0; k < nk; k++) {
            int32_t c = (int32_t)v->q[k];
            f32 e;
            if (c > 0)
                v->q[k] = (uint32_t)(c - 1);
            else if (c == 0) {
                v->s[8 + k] = v->ph[3] * WT[k];
                v->q[k] = (uint32_t)(int32_t)IDLE;
            }
            e = v->s[8 + k];
            if (e > 1e-5f) {
                v->s[8 + k] = e * dk;
                y += e * tsin(v->s[k] + idx * e * e * tsin(v->s[4 + k]));
            }
            v->s[k] += fk[k];
            if (v->s[k] >= 1.0f) v->s[k] -= 1.0f;
            v->s[4 + k] += fk[k] * a->fmr;
            if (v->s[4 + k] >= 1.0f) v->s[4 + k] -= 1.0f;
        }
        lp += s->kc * (y * tr - lp);
        out[i] = softclip(lp * 0.7f * s->dr) * s->rd;
    }
    v->s[12] = lp;
}

static void earrings_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const EAlgo *a = &TA[b->algo];
    const EB *s = &S[b->algo];
    f32 g[NSTR], rho[NSTR], fr[NSTR], ea, tnow, sp, bodyk = sat(s->body * 0.4f), p, vel = (f32)v->vel * (1.0f / 127.0f);
    f32 elp = v->s[13], bph = v->ph[0], bf = v->ph[4], bd = exp2fx(-9.0f * b->isr);
    uint32_t Li[NSTR], pk[NSTR], w = v->u[0] & RMASK, seed = v->u[2];
    int i, k, nk;

    if (n > CTRL) n = CTRL;
    tnow = v->ph[2] * b->isr;
    sp = a->spread * b->sr * (1.4f - 0.8f * vel);
    ea = s->en * rsqrtf((f32)s->nst) * (0.35f + 0.45f * vel);

    /* what the hand does, and when */
    while ((int)v->ph[5] < 5) {
        const SEv *e = &a->ev[(int)v->ph[5]];
        f32 amp = e->a * (e->ghost ? sat(s->tape * 1.5f) : 1.0f);
        if (e->kind == E_END || tnow < e->t) break;
        if (amp > 0.01f) {
            strike(v, e->kind, amp, s->nst, sp);
            if (a->bell > 0.0f) {                /* the earring's glint: a bell, a note of the chord, two octaves up */
                static const int8_t BN[4] = {0, 4, 7, 11};
                v->ph[1] = amp * a->bell * (0.5f + s->pluck);
                v->ph[4] = bf = mtof(v->pitch + b->bend + 24.0f + (f32)BN[rng_next(&seed) & 3u]) * b->isr;
                bph = 0.0f;
            }
        }
        v->ph[5] += 1.0f;
    }
    nk = KMAX(v) + 1;

    /* the tuning: TAPE's flutter and the note's own wow move every string */
    p = v->pitch + b->bend + (a->wow * 0.3f + 0.35f * s->tape) * (0.6f * tsin(v->age * 0.8f + v->r1) + 0.4f * tsin(v->age * 5.7f))
        + a->wow * exp2fx(-v->age * 9.0f);
    if (a->keys) {
        keys_render(v, b, a, s, out, n, p, nk);
        v->ph[2] += (f32)n;
        v->u[2] = seed;
        return;
    }
    for (k = 0; k < nk; k++) {
        f32 f = clampf(mtof(p + (f32)a->vo[k] + a->det * (f32)k), 40.0f, b->sr * 0.3f), t60, L, gg, comp;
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
        pk[k] = (uint32_t)clampf(a->pos * L, 1.0f, L - 1.0f);
    }

    for (i = 0; i < n; i++) {
        f32 sum = 0.0f, x, y, lpa, bpa, lpb, bpb;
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
        if (v->ph[1] > 1e-4f) {                  /* the bell */
            bph += bf;
            if (bph >= 1.0f) bph -= 1.0f;
            y += v->ph[1] * (tsin(bph) + 0.35f * tsin(bph * 2.76f));
            v->ph[1] *= bd;
        }
        v->s[12] += 0.004f * (y - v->s[12]);     /* a pluck's one-sided start leaves a little offset */
        y -= v->s[12];
        out[i] = softclip(y * s->dr) * s->rd;
    }
    v->s[13] = elp;
    v->ph[0] = bph;
    v->ph[2] += (f32)n;
    v->u[0] = (v->u[0] & 0xFFFF0000u) | w;
    v->u[2] = seed;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define FLOOR 158.0f
#define AX 172.0f                                /* where the earring's thread hangs from */

static struct {
    f32 th, thv, glint, pop, popv, x[NSTR], xv[NSTR], x2[NSTR], x2v[NSTR], hit[NSTR], rg;
    uint32_t seen;
    int side;
} D;

/* the hoop on its thread, its bead, and (a = how bright) a glint at its top right */
static APART void earring(f32 ax, f32 th, f32 a, f32 glint, f32 size)
{
    f32 bx = ax + 72.0f * sin_turns(th), by = 72.0f * cos_turns(th), r = 13.0f * size;
    g_line(ax, 0.0f, bx, by - r, 1.0f, a * 0.6f);
    g_ring(bx, by, r, 2.2f, a);
    g_disc(bx, by + r, 4.5f * size, a);
    if (glint > 0.04f) {
        f32 gx = bx + 0.7f * r, gy = by - 0.7f * r, l = 4.0f + 11.0f * glint;
        g_line(gx - l, gy, gx + l, gy, 1.2f, glint);
        g_line(gx, gy - l, gx, gy + l, 1.2f, glint);
        g_disc(gx, gy, 2.0f, glint);
    }
}

static APART void room(f32 warm, int algo)
{
    static const f32 WIN[8] = {18.0f, 24.0f, 102.0f, 24.0f, 102.0f, 114.0f, 18.0f, 114.0f};
    f32 lp[8] = {26.0f, FLOOR, 98.0f, FLOOR, 186.0f, 214.0f, 104.0f, 214.0f};
    g_rect(18.0f, 24.0f, 84.0f, 90.0f, 0.2f + 0.2f * warm);
    g_disc(81.0f, 46.0f, 8.0f + 5.0f * warm, 0.85f);                 /* the sun in the window */
    g_poly(WIN, 4, 1, 3.0f, 0.8f);
    g_line(60.0f, 24.0f, 60.0f, 114.0f, 3.0f, 0.8f);
    g_line(18.0f, 68.0f, 102.0f, 68.0f, 3.0f, 0.8f);
    g_fill(lp, 4, 0.06f + 0.12f * warm);                             /* its light on the floor */
    g_line(0.0f, FLOOR, 240.0f, FLOOR, 1.2f, 0.7f);
    g_ellipse(58.0f, 183.0f, 30.0f, 17.0f, 0.0f, 0.2f);              /* a head and shoulders, nobody in particular */
    g_disc(58.0f, 148.0f, 11.0f, 0.2f);
    if (algo == 7) {                                                 /* ART: cut-outs taped to the wall */
        static const f32 TRI[6] = {120.0f, 104.0f, 140.0f, 104.0f, 130.0f, 80.0f};
        g_poly(TRI, 3, 1, 1.4f, 0.4f);
        g_ring(150.0f, 118.0f, 8.0f, 1.4f, 0.4f);
        g_rect(120.0f, 120.0f, 14.0f, 14.0f, 0.22f);
        g_line(116.0f, 76.0f, 124.0f, 82.0f, 2.5f, 0.3f);
    }
}

static SMALL void earrings_draw(const Vis *vis)
{
    f32 dt = vis->dt, pluck = vis->k[0], warm = vis->k[1], pick = vis->k[2], tape = vis->k[3];
    f32 act = 0.0f, level = sat(vis->level * 3.0f), zeta = lerpf(0.25f, 0.04f, pluck), xy[2 * 13], th;
    int i, j, nst = 1 + (int)(pick * 3.999f);

    if (vis->fresh) {
        D.seen = vis->notes;
        D.th = D.thv = D.glint = D.pop = D.popv = 0.0f;
        D.rg = 1.0f;
        for (i = 0; i < NSTR; i++)
            D.hit[i] = -1.0f, D.x[i] = D.xv[i] = D.x2[i] = D.x2v[i] = 0.0f;
    }
    for (i = 0; i < NVOICE; i++)
        if (vis->v[i].on && vis->v[i].env > act)
            act = vis->v[i].env;
    if (vis->notes != D.seen) {                  /* a note: the earring is nudged and glints, the strings are picked in turn */
        D.seen = vis->notes;
        D.side = -D.side + (D.side == 0);
        D.thv += (0.06f + 0.07f * tape) * (f32)D.side * 6.2832f;
        D.glint = 1.0f;
        D.popv += 3.0f;
        D.rg = 0.0f;
        for (i = 0; i < NSTR; i++)
            D.hit[i] = (f32)i * (vis->algo == 1 ? 0.012f : 0.03f);
    }
    spring_z(&D.th, &D.thv, 0.0f, 4.2f, 0.12f, dt);
    spring_z(&D.pop, &D.popv, 0.0f, 20.0f, 0.3f, dt);
    D.glint = maxf(0.0f, D.glint - dt * (1.2f + 1.5f * (1.0f - pluck)));
    D.rg = minf(1.0f, D.rg + dt * 1.5f);
    th = D.th * (1.0f / 6.2832f);

    room(warm, vis->algo);
    if (vis->algo == 2) earring(AX + 24.0f, th * 0.7f - 0.012f, 0.55f, 0.0f, 0.8f);          /* PILLOW: a second, doubled */
    earring(AX, th, 0.95f, D.glint * (0.5f + 0.5f * pluck), 1.0f);
    if (vis->algo == 5 && D.glint > 0.05f) {                         /* SORE: a ragged halo, six frames a second */
        f32 bx = AX + 72.0f * sin_turns(th), by = 72.0f * cos_turns(th), a = (f32)(int)(vis->t * 6.0f);
        for (i = 0; i < 12; i++) {
            f32 an = (f32)i * (1.0f / 12.0f), rr = 20.0f + 6.0f * (f32)((i + (int)a) & 1) * (0.4f + tape);
            xy[2 * i] = bx + rr * cos_turns(an);
            xy[2 * i + 1] = by + rr * sin_turns(an);
        }
        g_poly(xy, 12, 1, 1.2f, 0.6f * D.glint);
    }
    if (vis->algo == 1) {                                            /* SWEET: the loop, going round */
        f32 an = (f32)(int)(vis->t * 12.0f) * (1.0f / 24.0f), cx = 160.0f, cy = 126.0f;
        g_ring(cx, cy, 20.0f, 1.0f, 0.3f);
        g_disc(cx + 20.0f * cos_turns(an), cy + 20.0f * sin_turns(an), 2.6f, 0.7f);
    }
    if (vis->algo == 6) {                                            /* THAI: a cassette and its two reels */
        f32 an = (f32)(int)(vis->t * (4.0f + 8.0f * tape)) * (1.0f / 12.0f);
        g_rect(198.0f, 112.0f, 36.0f, 22.0f, 0.2f);
        for (i = 0; i < 2; i++) {
            f32 cx = 207.0f + 18.0f * (f32)i;
            g_ring(cx, 123.0f, 5.0f, 1.2f, 0.8f);
            g_line(cx + 5.0f * cos_turns(an), 123.0f + 5.0f * sin_turns(an), cx - 5.0f * cos_turns(an), 123.0f - 5.0f * sin_turns(an), 1.0f, 0.6f);
        }
    }
    if (vis->algo == 3) {                                            /* RODRICK: a row of keys, one pressed */
        int key = (int)(vis->last_pitch) % 8;
        g_rect(128.0f, 136.0f, 96.0f, 14.0f, 0.12f);
        for (i = 0; i < 9; i++)
            g_line(128.0f + 12.0f * (f32)i, 136.0f, 128.0f + 12.0f * (f32)i, 150.0f, 1.0f, 0.5f);
        if (act > 0.05f) g_rect(128.0f + 12.0f * (f32)key, 136.0f, 12.0f, 14.0f, 0.5f * sat(act * 2.0f));
    }
    if (vis->algo == 4)                                              /* LADY: the bass's pulse, a ring that grows */
        g_ring(120.0f, 206.0f, 8.0f + 60.0f * ease_out(D.rg), 2.0f, 0.5f * (1.0f - D.rg));

    /* the strings along the bottom: each a shape of two springs, picked in order */
    for (i = 0; i < NSTR; i++) {
        f32 y0 = 190.0f + 11.0f * (f32)i, on = i < nst ? 1.0f : 0.0f, a = 0.2f + 0.65f * on;
        if (D.hit[i] > -0.5f) {
            D.hit[i] -= dt;
            if (D.hit[i] <= 0.0f) {
                D.hit[i] = -1.0f;
                D.xv[i] += 500.0f * (0.5f + 0.6f * pluck) * on;
                D.x2v[i] += 260.0f * on;
            }
        }
        spring_z(&D.x[i], &D.xv[i], 0.0f, 52.0f, zeta, dt);
        spring_z(&D.x2[i], &D.x2v[i], 0.0f, 104.0f, zeta * 1.4f, dt);
        for (j = 0; j < 13; j++) {
            f32 u = (f32)j / 12.0f;
            xy[2 * j] = -6.0f + 252.0f * u;
            xy[2 * j + 1] = y0 + (D.x[i] * sin_turns(u * 0.5f) + D.x2[i] * 0.4f * sin_turns(u));
        }
        g_poly(xy, 13, 0, 1.0f + 1.4f * pluck + (vis->algo == 4 && i == 3 ? 1.5f * level : 0.0f), a);
        g_disc(2.0f, y0, 2.2f, a);
        g_disc(238.0f, y0, 2.2f, a);
    }
}

const InstDef inst_earrings = {
    "EARRINGS",
    {252, 196, 96},
    {"PLUCK", "WARM", "PICK", "TAPE"},
    {"EARRING", "SWEET", "PILLOW", "RODRICK", "LADY", "SORE", "THAI", "ART"},
    {{55, 50, 40, 30}, 0, {0, 55, 100, 45}, {0, 55, 0, 0}, {14, 3, 22, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.32f,
    earrings_block, earrings_note, earrings_render, 0, earrings_draw,
};
