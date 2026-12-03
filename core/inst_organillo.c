/* ORGANILLO: inspired by LATIN MAFIA, "TODOS LOS DIAS TODO EL DIA" (2024); the algorithms are named after its tracks. The record starts from a distorted sample of
 * a Mexico City street organ (organillo) and turns it into angsty punk with garage production ("Siento que merezco
 * mas"), piano-backed trap ("Nunca he sido honesto"), a sudden rumbling synth ("Vivo si me exiges") and peaceful
 * harmonies ("Me estoy cayendo"); pop, R&B, Latin trap. The sound: two ranks of reed pipes that never agree on pitch
 * (a fresh out-of-tune offset every note), a bellows that runs short of wind and wheezes, a tinny small-speaker band,
 * and the sample's distortion (sample-rate reduction, bit crush, clip), under which sit an 808 and, per algorithm, a
 * piano and stacked harmony pipes. The picture is the cover: an overhead view of a crowd in the street (anonymous
 * heads and shoulders in rings) round the organ cart, its bellows, a row of pipes and its crank.
 *
 *   K1 WHEEZE  how far the bellows runs short           pitch sags, tone dulls; the bellows folds open wider
 *   K2 DETUNE  how out of tune the pipes are            pipes and crowd drift out of line
 *   K3 GRIT    sample crush and distortion              the crowd snaps to a coarser grid
 *   K4 808     the bass under the organ                 rings roll out of the cart and push the crowd
 */
#include "internal.h"
#include "dsp.h"

static f32 flr(f32 x) { return (f32)ifloor(x); }

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct OAlgo {
    f32 org, duty;                               /* organ level, reed pulse width */
    f32 oct;                                     /* the 4' rank's level */
    f32 hl, h1, h2;                              /* harmony pipes: level, their semitones above the note */
    f32 lp;                                      /* low-pass of the whole (Hz) */
    f32 pno, pdk;                                /* piano level, its decay (octaves a second) */
    f32 sub, sdk, spd;                           /* 808: level, decay (0: held), pitch drop in semitones */
    f32 rum;                                     /* second, beating sub and a slow noise on it (rumble) */
    f32 wz, dt;                                  /* wheeze depth, out-of-tune range in semitones */
    f32 cr, drive, gain;                         /* base sample-rate reduction, drive */
} OAlgo;

static const OAlgo OA[8] = {
    {1.00f, 0.35f, 0.35f, 0.0f, 0.0f, 0.0f, 3500.0f, 0.0f, 0.0f, 0.55f, 6.0f, 7.0f, 0.0f, 0.60f, 0.55f, 0.3f, 1.6f, 1.00f},   /* SENTADO */
    {0.85f, 0.25f, 0.60f, 0.5f, 7.0f, 12.0f, 6000.0f, 0.0f, 0.0f, 0.45f, 4.0f, 4.0f, 0.0f, 0.45f, 0.80f, 1.5f, 4.0f, 0.80f}, /* MEREZCO */
    {0.45f, 0.40f, 0.20f, 0.0f, 0.0f, 0.0f, 3000.0f, 0.90f, 3.0f, 0.95f, 3.0f, 12.0f, 0.0f, 0.50f, 0.35f, 0.2f, 1.4f, 0.90f}, /* HONESTO */
    {0.30f, 0.45f, 0.10f, 0.0f, 0.0f, 0.0f, 1100.0f, 0.0f, 0.0f, 0.95f, 0.0f, 0.0f, 0.90f, 0.70f, 0.30f, 0.2f, 2.8f, 0.85f}, /* EXIGES */
    {0.80f, 0.40f, 0.30f, 0.8f, 4.0f, 7.0f, 2600.0f, 0.0f, 0.0f, 0.30f, 5.0f, 3.0f, 0.0f, 0.60f, 0.30f, 0.0f, 1.0f, 1.00f}, /* CAYENDO */
    {0.95f, 0.30f, 0.35f, 0.0f, 0.0f, 0.0f, 2200.0f, 0.0f, 0.0f, 0.40f, 5.0f, 5.0f, 0.0f, 1.00f, 0.80f, 0.8f, 1.8f, 1.05f},   /* RUIDO */
    {0.55f, 0.25f, 0.25f, 0.0f, 0.0f, 0.0f, 4500.0f, 0.55f, 6.0f, 0.80f, 5.0f, 9.0f, 0.0f, 0.50f, 0.40f, 0.5f, 1.8f, 0.90f}, /* VEN */
    {0.75f, 0.40f, 0.30f, 0.6f, 3.0f, 7.0f, 1700.0f, 0.30f, 2.0f, 0.60f, 4.0f, 5.0f, 0.0f, 0.55f, 0.45f, 0.4f, 2.2f, 0.95f}, /* HACER */
};

static void org_block(const Blk *b) { (void)b; }

static void org_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    if (!v->u[0]) v->u[0] = 0x0A6A1100u + v->idx * 7919u;
    if (!v->u[1]) v->u[1] = 0x5EEDBA55u + v->idx * 104729u;
    if (v->env < 0.001f) {
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        for (i = 0; i < 10; i++) v->s[i] = 0.0f;
        v->s[5] = v->r2;                         /* where the bellows is in its stroke */
        v->s[6] = 1.0f;
    }
}

static void org_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const OAlgo *a = &OA[iclamp(b->algo, 0, 7)];
    f32 wz = b->k[0], dt = b->k[1], gr = b->k[2], lo = b->k[3];
    f32 t = v->age, isr = b->isr, base = v->pitch + b->bend;
    f32 press = 0.5f + 0.5f * tsin(v->s[5]), starved = (1.0f - press) * wz * a->wz;
    f32 g0 = v->s[6], g1 = 1.0f - 0.6f * starved, dg = (g1 - g0) * (1.0f / (f32)n);
    f32 nt = base + (v->r1 - 0.5f) * 2.0f * dt * a->dt - 0.6f * starved;      /* out of tune, and sagging */
    f32 dd = 1.0f + 0.002f + dt * 0.02f * a->dt;
    f32 f0 = minf(mtof(nt) * isr, 0.4f), f1 = f0 * dd, f2 = minf(f0 * 2.0f, 0.45f);
    f32 fa = minf(mtof(nt + a->h1) * isr, 0.45f), fb = minf(mtof(nt + a->h2) * isr, 0.45f);
    f32 sn = maxf(base - 24.0f, 8.0f) + a->spd * exp2fx(-t * 35.0f);
    f32 fs = minf(mtof(sn) * isr, 0.45f), fs2 = fs * 1.013f;
    f32 se = lo * a->sub * (a->sdk > 0.0f ? exp2fx(-minf(t * a->sdk, 30.0f)) : 1.0f);
    f32 pe = a->pno * exp2fx(-minf(t * a->pdk, 30.0f)), nz = 0.012f + 0.1f * wz;
    f32 lpk = minf(0.9f, H1_TAU * a->lp * (1.0f - 0.5f * starved) * isr), hpk = H1_TAU * 280.0f * isr;
    f32 drv = a->drive * (1.0f + 2.5f * gr), norm = 1.0f / softclip(drv * 0.5f);
    f32 hr = 1.0f / (1.0f + a->cr + 7.0f * gr * gr), lev = lerpf(120.0f, 7.0f, gr * gr);
    int i;

    for (i = 0; i < n; i++) {
        f32 m = pulse_bl(v->ph[0], f0, a->duty), d = pulse_bl(v->ph[1], f1, a->duty), o = pulse_bl(v->ph[2], f2, 0.5f);
        f32 y = 0.55f * m + 0.45f * d + a->oct * o, x, sv;
        if (a->hl > 0.0f) y += a->hl * 0.5f * (pulse_bl(v->ph[3], fa, 0.5f) + pulse_bl(v->ph[4], fb, 0.5f));
        if (pe > 0.001f) y += pe * (tsin(v->ph[0]) + 0.5f * tsin(v->ph[0] * 2.0f) + 0.25f * tsin(v->ph[0] * 3.0f));
        y = (y * a->org + nz * noise_s(&v->u[0])) * (g0 + dg * (f32)i);
        v->s[0] += lpk * (y - v->s[0]);          /* a small speaker: no lows, no highs */
        v->s[7] += hpk * (v->s[0] - v->s[7]);
        x = softclip((v->s[0] - 0.8f * v->s[7]) * drv) * norm;
        v->s[2] += hr;
        if (v->s[2] >= 1.0f) {                   /* the sample's rate and depth */
            v->s[2] -= 1.0f;
            v->s[1] = (f32)ifloor(x * lev + 0.5f) / lev;
        }
        sv = tsin(v->ph[5]);
        if (a->rum > 0.0f) {
            v->s[4] += 0.003f * (noise_s(&v->u[1]) - v->s[4]);
            sv = (sv + a->rum * tsin(v->s[8])) * (0.7f + 14.0f * a->rum * v->s[4]);
            v->s[8] += fs2;
            if (v->s[8] >= 1.0f) v->s[8] -= 1.0f;
        }
        out[i] = (v->s[1] + se * softclip(sv * 2.2f)) * a->gain * 0.8f;
        v->ph[0] += f0; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
        v->ph[1] += f1; if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
        v->ph[2] += f2; if (v->ph[2] >= 1.0f) v->ph[2] -= 1.0f;
        v->ph[3] += fa; if (v->ph[3] >= 1.0f) v->ph[3] -= 1.0f;
        v->ph[4] += fb; if (v->ph[4] >= 1.0f) v->ph[4] -= 1.0f;
        v->ph[5] += fs; if (v->ph[5] >= 1.0f) v->ph[5] -= 1.0f;
    }
    v->s[5] = fractf(v->s[5] + (1.5f + v->r1) * (f32)n * isr);
    v->s[6] = g1;
}

/* ---- picture ---------------------------------------------------------------------------- */
typedef struct VAlgo {
    f32 rings;                                   /* rings of crowd */
    f32 jit, swr;                                /* idle sway in px, and its steps a second */
    f32 push, ws;                                /* how far a note shoves the crowd, how fast the ring travels (px/s) */
    f32 dim;                                     /* the crowd's ink */
    f32 hat;                                     /* share of heads under a hat brim */
    f32 ring;                                    /* how bright the bass rings are */
    f32 keys, sun;                               /* a strip of piano keys; the long shadow of a day */
} VAlgo;

static const VAlgo VA[8] = {
    {3.0f, 1.5f, 3.0f, 4.0f, 110.0f, 0.85f, 0.0f, 1.0f, 0.0f, 0.0f},    /* SENTADO */
    {3.0f, 3.5f, 8.0f, 7.0f, 160.0f, 0.95f, 0.0f, 0.6f, 0.0f, 0.0f},    /* MEREZCO: a pit */
    {2.0f, 1.0f, 2.0f, 3.0f, 90.0f, 0.80f, 0.0f, 0.8f, 1.0f, 0.0f},     /* HONESTO: piano keys */
    {3.0f, 1.2f, 3.0f, 3.0f, 70.0f, 0.75f, 0.0f, 2.0f, 0.0f, 0.0f},     /* EXIGES: the rumble */
    {2.0f, 1.0f, 2.0f, 3.0f, 60.0f, 0.90f, 0.0f, 0.5f, 0.0f, 0.0f},     /* CAYENDO: calm */
    {3.0f, 3.0f, 6.0f, 4.0f, 80.0f, 0.80f, 0.0f, 0.6f, 0.0f, 0.0f},     /* RUIDO: a restless crowd */
    {2.0f, 2.0f, 5.0f, 5.0f, 120.0f, 0.95f, 0.0f, 0.9f, 1.0f, 0.0f},    /* VEN */
    {3.0f, 1.0f, 3.0f, 4.0f, 100.0f, 0.80f, 0.5f, 1.0f, 0.0f, 1.0f},    /* HACER: hats, a day going round */
};

#define NR 4
#define CX 120.0f
#define CY 116.0f
static const uint8_t RN[3] = {15, 20, 26};       /* heads a ring */
static f32 ra[NR], rg[NR], pl[12], wt, bw, en;
static int rn;
static uint32_t seen;

static f32 hashf(uint32_t i)
{
    i *= 2654435761u;
    i ^= i >> 15;
    i *= 2246822519u;
    i ^= i >> 13;
    return (f32)((i >> 8) & 0xffffu) * (1.0f / 65536.0f);
}

/* the crowd from above: a head and a pair of shoulders across the line to the cart, in rings; a note sends a
 * ring through them, GRIT snaps them to a grid, DETUNE puts them out of line */
static APART void org_crowd(const VAlgo *a, f32 t, f32 det, f32 gq, f32 eq)
{
    f32 tq = flr(t * a->swr) / a->swr, jit = a->jit * (0.3f + 0.7f * eq);
    int i, k, j, idx = 0, nr = (int)(a->rings + 0.5f);
    for (i = 0; i < nr; i++) {
        f32 r0 = 66.0f + 22.0f * (f32)i;
        for (k = 0; k < RN[i]; k++, idx++) {
            f32 h = hashf((uint32_t)idx), h2 = hashf((uint32_t)idx + 500u), push = 0.0f, an, r, x, y, c, s, al;
            for (j = 0; j < NR; j++) {
                f32 d = (r0 - 38.0f - a->ws * ra[j]) * (1.0f / 14.0f);
                if (ra[j] < 1.4f) push += rg[j] * a->push * exp2fx(-d * d * 1.44f) * (1.0f - ra[j] * 0.7f);
            }
            push = flr(push + 0.5f);
            an = ((f32)k + 0.5f * (f32)(i & 1)) / (f32)RN[i] + (h - 0.5f) * det * 0.5f / (f32)RN[i];
            r = r0 + (h2 - 0.5f) * det * 14.0f + push;
            x = CX + r * cos_turns(an) + jit * tsin(tq * 0.3f + h);
            y = CY + r * sin_turns(an) + jit * tsin(tq * 0.37f + h2 * 1.7f + 0.25f);
            x = flr(x / gq + 0.5f) * gq;
            y = flr(y / gq + 0.5f) * gq;
            c = cos_turns(an); s = sin_turns(an);
            al = minf(1.0f, a->dim + 0.04f * push);
            g_line(x + s * 5.0f, y - c * 5.0f, x - s * 5.0f, y + c * 5.0f, 6.5f, al * 0.8f);
            g_disc(x, y, 4.0f, al);
            if (h2 < a->hat) g_ring(x, y, 6.2f, 1.0f, al * 0.7f);
        }
    }
}

/* the cart: bellows on the back (folds open and shut), a barrel of pins, twelve pipes lit by the notes, and the crank */
static APART void org_cart(f32 det, f32 wz, f32 en_q, f32 crank)
{
    f32 ext = 2.0f * flr((4.0f + 14.0f * (0.2f + 0.8f * wz) * (0.5f + 0.5f * tsin(bw))) * 0.5f);
    int i;
    f32 ax = CX + 44.0f, ay = CY + 4.0f;
    for (i = 0; i < 5; i++) {
        f32 y = CY - 22.0f - ext * (f32)i * 0.2f;
        g_line(CX - 30.0f + (f32)i * 2.0f, y, CX + 30.0f - (f32)i * 2.0f, y, 1.3f, 0.8f);
    }
    g_line(CX - 30.0f, CY - 22.0f, CX - 22.0f, CY - 22.0f - ext, 1.3f, 0.8f);
    g_line(CX + 30.0f, CY - 22.0f, CX + 22.0f, CY - 22.0f - ext, 1.3f, 0.8f);
    g_rect(CX - 34.0f, CY - 22.0f, 68.0f, 44.0f, 0.22f);
    {
        f32 box[8];
        box[0] = CX - 34.0f; box[1] = CY - 22.0f; box[2] = CX + 34.0f; box[3] = CY - 22.0f;
        box[4] = CX + 34.0f; box[5] = CY + 22.0f; box[6] = CX - 34.0f; box[7] = CY + 22.0f;
        g_poly(box, 4, 1, 1.5f, 0.95f);
    }
    g_rect(CX - 26.0f, CY - 9.0f, 52.0f, 8.0f, 0.15f);                    /* the barrel, its pins */
    for (i = 0; i < 12; i++) g_disc(CX - 24.0f + 48.0f * hashf((uint32_t)i + 900u), CY - 5.0f + 2.5f * (hashf((uint32_t)i + 950u) - 0.5f) * 2.0f, 0.9f, 0.8f);
    for (i = 0; i < 12; i++) {
        f32 lit = flr(pl[i] * 4.0f) * 0.25f;
        g_disc(CX - 28.0f + 5.1f * (f32)i + (hashf((uint32_t)i + 700u) - 0.5f) * det * 3.0f, CY + 12.0f + (hashf((uint32_t)i + 800u) - 0.5f) * det * 6.0f, 2.2f, 0.7f + 0.3f * lit);
    }
    g_ring(ax, ay, 13.0f, 1.0f, 0.5f);
    g_disc(ax, ay, 3.0f, 0.8f);
    g_line(ax, ay, ax + 13.0f * cos_turns(crank), ay + 13.0f * sin_turns(crank), 2.4f, 0.8f);
    g_disc(ax + 13.0f * cos_turns(crank), ay + 13.0f * sin_turns(crank), 3.0f, 0.95f);
    (void)en_q;
}

static SMALL void org_draw(const Vis *vis)
{
    const VAlgo *a = &VA[iclamp(vis->algo, 0, 7)];
    f32 dt = vis->dt, t = vis->t, wz = vis->k[0], det = vis->k[1], grit = vis->k[2], lo = vis->k[3], lvl = 0.0f, eq;
    f32 gq = 1.0f + flr(grit * 5.99f);
    int i, j;

    if (vis->fresh) {
        seen = vis->notes;
        wt = bw = en = 0.0f;
        rn = 0;
        for (i = 0; i < NR; i++) ra[i] = 99.0f;
        for (i = 0; i < 12; i++) pl[i] = 0.0f;
    }
    for (i = 0; i < NVOICE; i++)
        if (vis->v[i].on) lvl = maxf(lvl, vis->v[i].env);
    en += (lvl - en) * minf(1.0f, dt * 6.0f);
    eq = flr(en * 4.0f) * 0.25f;
    if (en > 0.03f) {
        wt += dt * (1.2f + 1.5f * en);
        bw += dt * 1.8f;
    }
    if (vis->notes != seen) {                    /* a note: a ring leaves the cart, its pipe lights */
        seen = vis->notes;
        ra[rn] = 0.0f;
        rg[rn] = 0.6f + 0.4f * lvl;
        rn = (rn + 1) % NR;
        pl[(int)vis->last_pitch % 12] = 1.0f;
    }
    for (i = 0; i < NR; i++) ra[i] += dt;
    for (i = 0; i < 12; i++) pl[i] = maxf(0.0f, pl[i] - dt * 2.5f);

    if (a->sun > 0.0f) {                         /* all day (HACER): a shadow that goes round */
        f32 an = flr(t * (1.0f / 1.5f)) * (1.0f / 40.0f);
        g_beam(CX, CY, CX + 170.0f * cos_turns(an), CY + 170.0f * sin_turns(an), 12.0f, 36.0f, 0.2f, 0.05f, 1.0f);
    }
    org_crowd(a, t, det, gq, eq);
    for (j = 0; j < NR; j++) {                   /* the bass: a ring out of the cart */
        f32 al;
        if (ra[j] >= 1.4f) continue;
        al = 0.6f * lo * a->ring * (1.0f - ra[j] * 0.7f);
        if (al > 0.02f) g_ring(CX, CY, 38.0f + a->ws * ra[j], 1.0f + 2.0f * lo, al);
    }
    org_cart(det, wz, eq, flr(wt * 12.0f) * (1.0f / 12.0f));
    if (a->keys > 0.0f)
        for (i = 0; i < 12; i++) g_rect(36.0f + 14.0f * (f32)i, 224.0f, 12.0f, 12.0f, 0.7f + 0.25f * flr(pl[i] * 4.0f) * 0.25f);
}

const InstDef inst_organillo = {
    "ORGANILLO",
    {250, 168, 56},
    {"WHEEZE", "DETUNE", "GRIT", "808"},
    {"SENTADO", "MEREZCO", "HONESTO", "EXIGES", "CAYENDO", "RUIDO", "VEN", "HACER"},
    {{50, 40, 50, 25}, 0, {3, 55, 100, 70}, {0, 55, 0, 0}, {12, 4, 38, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.14f,
    org_block, org_note, org_render, 0, org_draw,
};
