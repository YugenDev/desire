/* EARRINGS: inspired by Malcolm Todd, "Sweet Boy" (2024): warm, nostalgic indie pop / R&B with retro keys and
 * grooving bass lines. The sound emulates the gear he is documented to use. The gear list is community-sourced
 * (Equipboard's page for him, weak, no interview or credit names gear): a Roland JU-06A (Boutique Juno-106),
 * shown by his producer in a breakdown of "Art House", and a Wurlitzer 120 electric piano in co-producer Charlie
 * Ziman's home studio, plus a Roland KC-80 keyboard amp on the early EPs. What a Juno-106 and a Wurlitzer 120
 * do is general knowledge of those instruments, not a claim about the record. No strings here at all.
 *   Juno-106 voice: one DCO (saw + pulse with PWM, from one ramp) + square sub + noise, a 4-step high-pass,
 *     a 24 dB resonant low-pass with an envelope and key tracking, chorus I / II / I+II (a BBD delay pair).
 *     The JU-06A adds a chord memory, used by ARTHOUS. The ADSR is the instrument's own envelope.
 *   Wurlitzer 120: a struck steel reed (a long fundamental and two quickly dying inharmonic modes), a hammer
 *     thump, the electrostatic pickup's asymmetric curve (the bark that grows with velocity) and the
 *     built-in tremolo. RODRICK runs it through a driven amp, standing in for the KC-80.
 * Algorithms are named for tracks: EARRING (pad), ROOMMAT (chorus bass), THAI (brass stab), LADY (PWM lead),
 * ARTHOUS (chord patch), SWEET (Wurlitzer), RODRICK (Wurlitzer, amp driven), PILLOW (soft Wurlitzer).
 * Picture: a sunny bedroom (window, a patch of light, a generic head-and-shoulders), a hoop earring on a
 * thread that swings and glints at every note, and along the bottom a small Juno-style module with sliders
 * and keys beside a Wurlitzer outline. A candle in a jar on the floor is the battery (as tall as the charge,
 * a halo leaving its flame on USB power).
 *
 *   K1 CUTOFF  the Juno's filter (Wurlitzer: the amp's tone)          the first slider
 *   K2 CHORUS  how much of the chorus is mixed in, on every patch     the second slider
 *   K3 LFO     PWM, vibrato and filter wobble (Wurlitzer: tremolo)    the third slider, the sun
 *   K4 DRIVE   the amp / output stage, pushed                         the fourth slider, the earring swings wider
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
#define RM 511                                   /* the chorus' ring: half of a ks_line row */

typedef struct EAlgo {
    uint8_t wur, nc, chm;                        /* a Wurlitzer, not a Juno; chord notes; chorus mode 0 I, 1 II, 2 I+II */
    f32 saw, pul, sub, nz;                       /* the Juno's mixer */
    f32 pw, pwm, vib;                            /* pulse width, PWM depth, vibrato (semitones), all x the LFO knob */
    f32 fc, kt, res, fe, fd, fs, hp;             /* cutoff Hz, key tracking, resonance, envelope octaves/decay/sustain, HPF Hz */
    f32 lr;                                      /* LFO / tremolo rate, Hz */
    f32 bark, tau, thump;                        /* the Wurlitzer: pickup curve, reed decay seconds, hammer */
    f32 dr, lv;                                  /* drive at the knob's middle, level */
    int8_t vo[3];
} EAlgo;

static const EAlgo TA[NALGO] = {
    /* EARRING */ {0, 1, 2, 0.6f, 0.6f, 0.3f, 0.02f, 0.5f, 0.30f, 0.0f, 1800, 0.7f, 0.2f, 0.6f, 1.2f, 0.6f, 0, 0.6f,
                   0, 0, 0, 1.0f, 1.30f, {0, 0, 0}},
    /* ROOMMAT */ {0, 1, 0, 0.4f, 0.3f, 0.8f, 0.0f, 0.3f, 0.10f, 0.0f, 700, 0.3f, 0.15f, 1.5f, 0.25f, 0.15f, 0, 0.5f,
                   0, 0, 0, 1.1f, 0.54f, {0, 0, 0}},
    /* THAI    */ {0, 1, 1, 0.9f, 0.2f, 0.2f, 0.0f, 0.5f, 0.15f, 0.1f, 1100, 0.8f, 0.1f, 2.2f, 0.35f, 0.5f, 250, 5.0f,
                   0, 0, 0, 1.3f, 1.41f, {0, 0, 0}},
    /* LADY    */ {0, 1, 0, 0.1f, 1.0f, 0.25f, 0.0f, 0.5f, 0.40f, 0.25f, 3000, 0.9f, 0.25f, 0.5f, 0.5f, 0.7f, 0, 5.5f,
                   0, 0, 0, 1.0f, 0.61f, {0, 0, 0}},
    /* ARTHOUS */ {0, 3, 2, 0.6f, 0.5f, 0.3f, 0.0f, 0.5f, 0.25f, 0.0f, 1500, 0.8f, 0.2f, 0.8f, 1.5f, 0.5f, 0, 0.7f,
                   0, 0, 0, 1.0f, 3.10f, {0, 7, 16}},
    /* SWEET   */ {1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 4500, 0, 0.1f, 0, 0, 0, 0, 5.2f,
                   0.55f, 1.6f, 0.15f, 1.0f, 1.81f, {0, 0, 0}},
    /* RODRICK */ {1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 3500, 0, 0.1f, 0, 0, 0, 0, 5.8f,
                   0.9f, 1.3f, 0.25f, 2.2f, 1.63f, {0, 0, 0}},
    /* PILLOW  */ {1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 2200, 0, 0.1f, 0, 0, 0, 0, 3.8f,
                   0.25f, 2.4f, 0.1f, 1.0f, 2.81f, {0, 0, 0}},
};

typedef struct EB {                              /* what block() works out for each algorithm */
    f32 cm, wet, lfo, dr, rd;
    f32 cd[3];                                   /* chorus: rate, depth in samples, centre in samples */
} EB;
static EB S[NALGO];

static void earrings_block(const Blk *b)
{
    const EAlgo *a = &TA[b->algo];
    EB *s = &S[b->algo];
    static const f32 CR[3] = {0.513f, 0.863f, 9.75f}, CD[3] = {1.4f, 1.4f, 0.35f};
    {                                            /* CUTOFF: the spectrum's energy sits in the first octaves above the note, so the knob */
        f32 k = b->k[0];                         /* spends its first quarter on less of them: the middle stays where it was */
        s->cm = exp2fx(5.0f * (0.35f * k + 0.65f * k * k - 0.389f));
    }
    s->wet = 0.85f * b->k[1];
    s->lfo = b->k[2];
    s->dr = a->dr * (0.5f + 3.5f * b->k[3] * b->k[3]);
    s->rd = a->lv * rsqrtf(0.3f + 0.6f * s->dr * s->dr);
    s->cd[0] = CR[a->chm];
    s->cd[1] = CD[a->chm] * 0.001f * b->sr * (0.3f + 0.7f * s->wet);
    s->cd[2] = 0.0032f * b->sr;
}

static void earrings_note(Voice *v, const Blk *b)
{
    const EAlgo *a = &TA[b->algo];
    f32 vl = (f32)v->vel * (1.0f / 127.0f);
    int i;
    if (v->env < 0.001f) {                       /* a voice that was quiet starts from silence */
        f32 *rg = ks_line[v->idx][0];
        for (i = 0; i <= RM; i++)
            rg[i] = 0.0f;
        for (i = 0; i < 14; i++)
            v->s[i] = 0.0f;
        for (i = 0; i < 6; i++)
            v->ph[i] = 0.0f;
        v->u[0] = 0;
    }
    if (!v->u[2]) v->u[2] = 0x2545F491u + (uint32_t)v->idx * 7919u;
    v->u[2] ^= (uint32_t)v->vel * 2654435761u;
    v->s[6] = 1.0f;                              /* the reed: its three modes' loudness, and the hammer's */
    v->s[7] = a->bark * (0.15f + 0.85f * vl) * 0.5f;
    v->s[8] = a->bark * vl * vl * 0.3f;
    v->s[9] = a->thump * (0.3f + vl);
}

static void earrings_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const EAlgo *a = &TA[b->algo];
    const EB *s = &S[b->algo];
    f32 *rg = ks_line[v->idx][0], fq[3], dk[3], x, y, lp1, lp2, bp, vl = (f32)v->vel * (1.0f / 127.0f);
    f32 p, lf, lfo, fc, tr = 1.0f, duty = 0.5f, la, lb, d1, dd, hk, q, th, bark = 0.0f;
    uint32_t w = v->u[0], seed = v->u[2];
    Svf f1, f2;
    int i, j;

    if (n > CTRL) n = CTRL;
    lf = tsin(v->age * a->lr + v->r1);
    lfo = lf * s->lfo;
    p = v->pitch + b->bend + a->vib * lfo;
    la = tsin(v->age * s->cd[0]);
    lb = tsin((v->age + (f32)n * b->isr) * s->cd[0]);
    d1 = s->cd[2] + s->cd[1] * la;
    dd = (s->cd[2] + s->cd[1] * lb - d1) * (1.0f / (f32)n);
    hk = clampf(6.2832f * a->hp * b->isr, 0.0f, 0.5f);
    if (a->wur) {
        f32 t0 = a->tau * exp2fx(-(p - 60.0f) * (1.0f / 20.0f));
        fq[0] = clampf(mtof(p), 20.0f, b->sr * 0.4f) * b->isr;
        fq[1] = fq[0] * 6.267f;
        fq[2] = fq[0] * 17.55f;
        if (fq[2] > 0.45f) fq[2] = 0.0f;
        dk[0] = exp2fx(-1.4427f * b->isr / t0);
        dk[1] = exp2fx(-1.4427f * b->isr / (0.14f * t0));
        dk[2] = exp2fx(-1.4427f * b->isr / (0.05f * t0));
        tr = 1.0f - 0.9f * s->lfo * (0.5f + 0.5f * lf);          /* the tremolo: the LFO knob is its depth */
        bark = a->bark * (0.2f + 0.8f * vl);
        q = 0.7f;
        fc = a->fc * s->cm;
    } else {
        f32 fe = a->fs + (1.0f - a->fs) * exp2fx(-v->age * 1.4427f / a->fd);
        for (j = 0; j < a->nc; j++)
            fq[j] = clampf(mtof(p + (f32)a->vo[j]), 16.0f, b->sr * 0.4f) * b->isr;
        duty = clampf(a->pw + a->pwm * lfo, 0.06f, 0.94f);
        fc = a->fc * s->cm * exp2fx(a->kt * (p - 60.0f) * (1.0f / 12.0f) + a->fe * fe + 0.8f * lfo);
        q = 0.6f + 7.0f * a->res;
    }
    svf_set(&f1, fc, q, b->isr);
    svf_set(&f2, fc, 0.707f, b->isr);

    for (i = 0; i < n; i++) {
        if (a->wur) {                            /* the reed, and what the pickup makes of it */
            f32 r = v->s[6] * tsin(v->ph[0]) + v->s[7] * tsin(v->ph[1]) + v->s[8] * tsin(v->ph[2]);
            for (j = 0; j < 3; j++) {
                v->s[6 + j] *= dk[j];
                v->ph[j] += fq[j];
                v->ph[j] -= (f32)(int)v->ph[j];
            }
            r *= 0.5f;
            x = r / (1.0f - bark * r);           /* the pickup's gap closes as the reed swings: even harmonics */
            v->s[5] += 0.002f * (x - v->s[5]);   /* (its offset is blocked) */
            x -= v->s[5];
            th = noise_s(&seed) * v->s[9];
            v->s[9] *= 0.995f;
            v->s[10] += 0.2f * (th - v->s[10]);
            x += v->s[10] * 2.0f;
        } else {                                 /* the DCO(s): saw and pulse from one ramp, the sub, noise */
            x = 0.0f;
            for (j = 0; j < a->nc; j++) {
                x += a->saw * saw_bl(v->ph[j], fq[j]);
                x += a->pul * pulse_bl(v->ph[j], fq[j], duty);
                v->ph[j] += fq[j];
                v->ph[j] -= (f32)(int)v->ph[j];
            }
            x += a->sub * pulse_bl(v->ph[3], fq[0] * 0.5f, 0.5f) + a->nz * noise_s(&seed);
            v->ph[3] += fq[0] * 0.5f;
            v->ph[3] -= (f32)(int)v->ph[3];
            x *= 0.9f - 0.2f * (f32)a->nc;
            if (hk > 0.0f) {                     /* the high-pass */
                v->s[4] += hk * (x - v->s[4]);
                x -= v->s[4];
            }
        }
        SVF_TICK(f1, &v->s[0], x, lp1, bp);
        SVF_TICK(f2, &v->s[2], lp1, lp2, bp);
        x = lp2 * tr;
        rg[w & RM] = x;                          /* chorus: the dry signal and two taps, moved in opposite directions */
        {
            f32 e1 = d1 + dd * (f32)i, e2 = 2.0f * s->cd[2] - e1, t1, t2;
            int k1 = (int)e1, k2 = (int)e2;
            uint32_t i1 = w - (uint32_t)k1, i2 = w - (uint32_t)k2;
            t1 = rg[i1 & RM] + (rg[(i1 - 1u) & RM] - rg[i1 & RM]) * (e1 - (f32)k1);
            t2 = rg[i2 & RM] + (rg[(i2 - 1u) & RM] - rg[i2 & RM]) * (e2 - (f32)k2);
            y = x * (1.0f - 0.45f * s->wet) + s->wet * 0.7f * (t1 + t2);
        }
        w++;
        out[i] = softclip(y * s->dr) * s->rd;
    }
    v->u[0] = w & RM;
    v->u[2] = seed;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define FLOOR 158.0f
#define AX 172.0f                                /* where the earring's thread hangs from */

static struct {
    f32 th, thv, glint, sl[8];
    uint32_t seen;
    int side;
} D;

/* the hoop on its thread, its bead, and (a = how bright) a glint at its top right */
static APART void earring(f32 ax, f32 th, f32 a, f32 glint)
{
    f32 bx = ax + 72.0f * sin_turns(th), by = 72.0f * cos_turns(th), r = 13.0f;
    g_line(ax, 0.0f, bx, by - r, 1.0f, a * 0.6f);
    g_ring(bx, by, r, 2.2f, a);
    g_disc(bx, by + r, 4.5f, a);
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
    if (algo == 4) {                                                 /* ARTHOUS: cut-outs taped to the wall */
        static const f32 TRI[6] = {120.0f, 104.0f, 140.0f, 104.0f, 130.0f, 80.0f};
        g_poly(TRI, 3, 1, 1.4f, 0.4f);
        g_ring(150.0f, 118.0f, 8.0f, 1.4f, 0.4f);
        g_rect(120.0f, 120.0f, 14.0f, 14.0f, 0.22f);
        g_line(116.0f, 76.0f, 124.0f, 82.0f, 2.5f, 0.3f);
    }
}

/* the battery: a candle in a jar on the floor by the wall, as tall as the charge; on USB power a halo of
 * warmth leaves its flame */
static APART void candle(const Vis *vis)
{
    static const f32 JAR[8] = {206.0f, 104.0f, 206.0f, FLOOR - 1.0f, 228.0f, FLOOR - 1.0f, 228.0f, 104.0f};
    f32 br, y, q;
    if (vis->batt < 0.0f) return;
    br = batt_blink(vis);
    y = (f32)(int)(FLOOR - 3.0f - (5.0f + 34.0f * sat(vis->batt)) + 0.5f);
    g_poly(JAR, 4, 0, 1.3f, 0.45f);
    g_rect(209.0f, y, 16.0f, FLOOR - 2.0f - y, 0.55f * br);
    g_line(209.0f, y, 225.0f, y, 2.0f, 0.95f * br);
    g_line(217.0f, y, 217.0f, y - 4.0f, 1.2f, 0.6f);
    g_ellipse(217.0f, y - 10.0f, 3.5f, 6.5f, 0.0f, br);
    g_glow(217.0f, y - 9.0f, 14.0f, 0.4f * br);
    if (vis->batt_usb) {
        q = (f32)(int)(fractf(vis->t * 0.8f) * 6.0f) * (1.0f / 6.0f);
        g_ring(217.0f, y - 10.0f, 9.0f + 9.0f * q, 1.5f, 1.0f - 0.7f * q);
    }
}

/* a small Juno-style module: eight sliders, a key strip. sl = where the caps are, key = the key held (-1: none) */
static APART void juno(const f32 *sl, int key, f32 a)
{
    int i;
    g_rect(6.0f, 198.0f, 146.0f, 38.0f, 0.1f * a + 0.05f);
    g_line(6.0f, 198.0f, 152.0f, 198.0f, 1.2f, 0.6f * a);
    g_line(6.0f, 198.0f, 6.0f, 236.0f, 1.2f, 0.4f * a);
    g_line(152.0f, 198.0f, 152.0f, 236.0f, 1.2f, 0.4f * a);
    for (i = 0; i < 8; i++) {
        f32 x = 15.0f + 17.0f * (f32)i;
        g_line(x, 202.0f, x, 218.0f, 1.0f, 0.35f * a);
        g_rect(x - 3.0f, 217.0f - 15.0f * sat(sl[i]), 6.0f, 3.0f, 0.9f * a);
    }
    for (i = 0; i < 12; i++)
        g_line(8.0f + 11.7f * (f32)i, 223.0f, 8.0f + 11.7f * (f32)i, 234.0f, 1.0f, 0.4f * a);
    if (key >= 0)
        g_rect(8.0f + 11.7f * (f32)(key % 12), 223.0f, 11.0f, 11.0f, 0.55f);
}

/* a Wurlitzer 120 in outline: the lid and music desk, the case, a key strip */
static APART void wurli(int key, f32 a)
{
    static const f32 LID[8] = {166.0f, 214.0f, 172.0f, 200.0f, 228.0f, 200.0f, 234.0f, 214.0f};
    int i;
    g_poly(LID, 4, 0, 1.2f, 0.6f * a);
    g_rect(162.0f, 214.0f, 76.0f, 18.0f, 0.1f * a + 0.05f);
    g_line(162.0f, 214.0f, 238.0f, 214.0f, 1.2f, 0.6f * a);
    g_line(162.0f, 214.0f, 162.0f, 236.0f, 1.2f, 0.4f * a);
    g_line(238.0f, 214.0f, 238.0f, 236.0f, 1.2f, 0.4f * a);
    for (i = 0; i < 9; i++)
        g_line(166.0f + 8.0f * (f32)i, 222.0f, 166.0f + 8.0f * (f32)i, 234.0f, 1.0f, 0.4f * a);
    if (key >= 0)
        g_rect(166.0f + 8.0f * (f32)(key % 8), 222.0f, 8.0f, 12.0f, 0.55f);
}

static SMALL void earrings_draw(const Vis *vis)
{
    static const uint8_t SL[NALGO][4] = {{60, 20, 40, 60}, {80, 15, 30, 55}, {30, 50, 25, 70}, {90, 25, 50, 40},
                                         {50, 30, 20, 60}, {40, 55, 10, 20}, {70, 80, 60, 30}, {20, 40, 30, 70}};
    f32 dt = vis->dt, warm = vis->k[1], tape = vis->k[3], act = 0.0f;
    int i, key, w = vis->algo >= 5;

    if (vis->fresh) {
        D.seen = vis->notes;
        D.th = D.thv = D.glint = 0.0f;
        for (i = 0; i < 8; i++)
            D.sl[i] = 0.0f;
    }
    for (i = 0; i < NVOICE; i++)
        if (vis->v[i].on && vis->v[i].env > act)
            act = vis->v[i].env;
    if (vis->notes != D.seen) {                  /* a note: the earring is nudged and glints */
        D.seen = vis->notes;
        D.side = -D.side + (D.side == 0);
        D.thv += (0.06f + 0.07f * tape) * (f32)D.side * 6.2832f;
        D.glint = 1.0f;
    }
    spring_z(&D.th, &D.thv, 0.0f, 4.2f, 0.12f, dt);
    D.glint = maxf(0.0f, D.glint - dt * 1.8f);
    for (i = 0; i < 8; i++) {                    /* the caps follow the knobs, the patch and the note */
        f32 t = i < 4 ? vis->k[i] : (i == 7 ? act : (f32)SL[vis->algo][i - 4 + (i == 7)] * 0.01f);
        D.sl[i] += (t - D.sl[i]) * sat(dt * 10.0f);
    }
    room(warm, vis->algo);
    candle(vis);
    earring(AX, D.th * (1.0f / 6.2832f), 0.95f, D.glint);
    key = act > 0.05f ? (int)vis->last_pitch : -1;
    juno(D.sl, w ? -1 : key, w ? 0.5f : 1.0f);
    wurli(w ? key : -1, w ? 1.0f : 0.5f);
}

const InstDef inst_earrings = {
    "KEEPSAKE",
    {252, 196, 96},
    {"CUTOFF", "CHORUS", "LFO", "DRIVE"},
    {"HOOP", "BUNKBED", "TAKEOUT", "BELLE", "CINEMA", "CANDY", "DIARY", "SLUMBER"},
    {{55, 50, 40, 30}, 0, {0, 55, 100, 45}, {0, 55, 0, 0}, {14, 3, 22, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.227f,
    earrings_block, earrings_note, earrings_render, 0, earrings_draw,
};
