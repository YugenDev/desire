/* ORGANILLO: inspired by LATIN MAFIA, "TODOS LOS DIAS TODO EL DIA" (2024). The algorithms are named after its tracks.
 *
 * No synth, DAW or plugin of the band is documented anywhere (searched), so none is imitated and no gear is named.
 * What is documented for the album, and what each algorithm emulates (Rolling Stone en Espanol, Wikipedia, LA Times):
 *   - "Siento que merezco mas" defined the album's sound; it carries a sample of a Mexico City street organ
 *     (organillo), distorted (Wikipedia; one fan page also says it): MEREZCO, the sound of a sampled barrel organ,
 *     resampled, crushed, clipped and slightly time-stretched, all synthesized: reed pulses in two grains that repeat
 *     and slide. No recording is used (none is anywhere in this firmware).
 *   - Mike (Miguel Angel) de la Rosa produced, and bought a steel drum in Los Angeles, heard at the end of "y como te
 *     digo que": COMODIG, a modal steel pan (tuned 1:2:3 modes, inharmonic upper modes, mallet knock; the partial
 *     ratios are general pan acoustics, not album data).
 *   - Milton sampled bathroom soap from a bar's restroom for "me estoy cayendo": CAYENDO, a foley slap and squeak
 *     looped as a pitched sampler instrument (a resonator tuned to the key rings the noise burst).
 *   - Piano-backed trap, "Nunca he sido honesto": HONESTO, a piano with a pitch-dropping 808 under it.
 *   - A sudden rumbling synth, "Vivo si me exiges" (LA Times): EXIGES, detuned saws an octave down, noise-shaken,
 *     whose filter opens suddenly.
 *   - Peaceful harmonies, "Me estoy cayendo": SENTADO, a soft stack of pipes in a major chord.
 *   - Pop, R&B, Latin trap, garage production: VEN is the organ chopped by a trap gate over a rising 808, RUIDO a
 *     garage wall of organ, hiss and bit crush. These two track names carry inferred rebuilds, not documented sounds.
 * The picture is the cover: an overhead view of a crowd round the organ cart, its bellows, pipes and crank; a steel
 * drum outline (COMODIG) and soap bubbles (CAYENDO) show the source.
 *
 *   K1 WARP   the sample's varispeed: wobble and sag of pitch, grain slide    the bellows folds open wider
 *   K2 BODY   tone: low-pass of the whole, and how long the modes ring        the crowd's idle sway
 *   K3 GRIT   sample-rate and bit crush, drive                               the crowd snaps to a coarser grid
 *   K4 808    level of the bass under the sample                             rings roll out of the cart
 */
#include "internal.h"
#include "dsp.h"

static f32 flr(f32 x) { return (f32)ifloor(x); }

/* tsin for t >= 0 (every phase here is): no floor, the whole part is dropped by a cast */
static inline f32 tsinp(f32 t)
{
    f32 x;
    int32_t i;
    t -= (f32)(int32_t)t;
    x = t * (f32)SIN_N;
    i = (int32_t)x;
    x -= (f32)i;
    return sin_tab[i] + (sin_tab[i + 1] - sin_tab[i]) * x;
}

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct OAlgo {
    f32 duty, oct;                               /* reed pulse width, the 4' rank's level */
    f32 hp, lp;                                  /* high-pass, low-pass (Hz) */
    f32 drv, cr, lv;                             /* drive, base sample-rate reduction, base levels of the bit depth */
    f32 sub, sdk, spd;                           /* 808: level, decay (0: held), pitch drop in semitones */
    f32 wz, dt;                                  /* WARP depth in semitones, random out-of-tune range in semitones */
    f32 nz, st, gh, gain;                        /* noise, grain slide (turns), grain rate (Hz), level */
} OAlgo;

static const OAlgo OA[8] = {
    {0.5f, 0.0f, 120.0f, 3200.0f, 1.0f, 0.15f, 600.0f, 0.35f, 2.5f, 0.0f, 1.2f, 0.15f, 0.03f, 0.0f, 0.0f, 1.22f},  /* SENTADO */
    {0.3f, 0.6f, 280.0f, 5000.0f, 3.2f, 1.2f, 90.0f, 0.8f, 3.0f, 6.0f, 4.0f, 0.6f, 0.03f, 0.4f, 11.0f, 0.87f},     /* MEREZCO */
    {0.5f, 0.0f, 150.0f, 6500.0f, 1.1f, 0.0f, 1500.0f, 0.6f, 1.5f, 3.0f, 1.0f, 0.05f, 0.0f, 0.0f, 0.0f, 1.12f},   /* COMODIG */
    {0.5f, 0.0f, 80.0f, 3500.0f, 1.2f, 0.1f, 800.0f, 1.1f, 1.1f, 8.0f, 0.6f, 0.08f, 0.0f, 0.0f, 0.0f, 0.92f},     /* HONESTO */
    {0.5f, 0.0f, 35.0f, 900.0f, 2.4f, 0.3f, 200.0f, 0.8f, 0.0f, 0.0f, 1.0f, 0.1f, 0.0f, 0.0f, 0.0f, 0.96f},       /* EXIGES */
    {0.5f, 0.0f, 150.0f, 5000.0f, 1.4f, 0.4f, 200.0f, 0.6f, 4.0f, 5.0f, 2.5f, 0.2f, 0.0f, 0.0f, 0.0f, 2.30f},     /* CAYENDO */
    {0.25f, 0.35f, 220.0f, 4200.0f, 1.8f, 0.6f, 160.0f, 1.0f, 1.4f, 7.0f, 2.5f, 0.3f, 0.03f, 0.25f, 14.0f, 1.03f}, /* VEN */
    {0.35f, 0.5f, 300.0f, 2400.0f, 3.0f, 2.2f, 60.0f, 0.7f, 6.0f, 4.0f, 3.0f, 0.8f, 0.30f, 0.5f, 7.0f, 0.96f},    /* RUIDO */
};
static const f32 PA[2][5] = {{1.0f, 0.7f, 0.6f, 0.35f, 0.2f}, {1.0f, 0.55f, 0.3f, 0.18f, 0.0f}};   /* modes: pan, piano */
static const f32 PD[2][5] = {{1.4f, 1.4f, 2.4f, 3.6f, 6.0f}, {0.9f, 1.4f, 2.2f, 3.2f, 0.0f}};       /* their decays, octaves a second */
static const f32 PR[5] = {1.0f, 1.004f, 2.0f, 3.01f, 4.2f};                                         /* the pan's mode ratios */

static void org_block(const Blk *b) { (void)b; }

static void org_note(Voice *v, const Blk *b)
{
    int i, al = iclamp(b->algo, 0, 7), pi = al == 3;
    if (!v->u[0]) v->u[0] = 0x0A6A1100u + v->idx * 7919u;
    if (!v->u[1]) v->u[1] = 0x5EEDBA55u + v->idx * 104729u;
    if (v->env < 0.001f) {
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        for (i = 0; i < 14; i++) v->s[i] = 0.0f;
        v->s[5] = v->r2;                         /* where the bellows is in its stroke */
        v->s[6] = 1.0f;
        v->ph[1] = v->r1;
        if (al == 2 || pi)
            for (i = 0; i < 5; i++) v->s[8 + i] = PA[pi][i];
        if (al == 2 || pi) v->s[13] = 1.0f;      /* the mallet's, the hammer's knock */
        if (al == 5) v->s[12] = 1.0f;            /* the slap */
    }
}

/* pulse_bl, but away from an edge (nearly always) it is the bare level */
static inline f32 opulse(f32 ph, f32 dt, f32 duty, f32 dc)
{
    f32 d = ph - duty;
    if (ph < dt || ph > 1.0f - dt || (d < dt && d > -dt)) return pulse_bl(ph, dt, duty);
    return (d < 0.0f ? 1.0f : -1.0f) - dc;
}

static void org_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int al = iclamp(b->algo, 0, 7), pi = al == 3, i, j;
    const OAlgo *a = &OA[al];
    f32 wz = b->k[0], bd = b->k[1], gr = b->k[2], lo = b->k[3];
    f32 t = v->age, isr = b->isr, base = v->pitch + b->bend;
    f32 press = 0.5f + 0.5f * tsinp(v->s[5]), starved = (1.0f - press) * wz;
    f32 g0 = v->s[6], g1 = 1.0f - 0.5f * starved, dg = (g1 - g0) * (1.0f / (f32)n);
    f32 nt = base + (v->r1 - 0.5f) * 2.0f * a->dt * (0.4f + wz) - a->wz * starved;      /* out of tune, and sagging */
    f32 dd = 1.0f + 0.0015f + 0.012f * wz, f0 = minf(mtof(nt) * isr, 0.4f), ff[5], dk[5], mk, mdk;
    f32 sn = maxf(base - 24.0f, 8.0f) + a->spd * exp2fx(-minf(t * 35.0f, 30.0f));
    f32 fs = minf(mtof(sn) * isr, 0.45f);
    f32 se = minf(2.0f * lo * a->sub, 1.6f) * (a->sdk > 0.0f ? exp2fx(-minf(t * a->sdk, 30.0f)) : 1.0f);
    f32 lpf = a->lp * exp2fx((bd - 0.5f) * 3.0f) * (al == 4 ? 1.0f + 5.0f * exp2fx(-minf(t * 7.0f, 30.0f)) : 1.0f);
    f32 lpk = minf(0.9f, H1_TAU * lpf * (1.0f - 0.5f * starved) * isr), hpk = H1_TAU * a->hp * isr;
    f32 drv = a->drv * (1.0f + 2.5f * gr), norm = 1.0f / softclip(drv * 0.5f);
    f32 hr = 1.0f / (1.0f + a->cr + 7.0f * gr * gr), lev = lerpf(a->lv, 6.0f, gr * gr);
    f32 sub, og, dc, f20, f21, nz = a->nz, duty = a->duty, oct = a->oct, jm = a->st * wz, gstep = a->gh * isr, sdec = al == 5 ? exp2fx(-14.0f * isr) : 0.0f, lr = (3.0f + v->r2) * isr, ilev = 1.0f / lev;
    int np = al == 0 || al == 2 ? 5 : al == 4 ? 3 : al == 5 ? 0 : 2;   /* phases a voice advances */

    sub = 0.0f; og = a->gain * 0.8f; dc = 2.0f * a->duty - 1.0f;
    ff[0] = f0; ff[1] = f0 * dd; ff[2] = ff[3] = ff[4] = 0.0f;
    mk = mdk = 0.0f;
    if (al == 2 || pi) {                         /* only the modal ones ring */
        mk = exp2fx((0.5f - bd) * 2.5f);         /* BODY: the longer the modes ring */
        mdk = exp2fx(-900.0f * isr);
        for (j = 0; j < 5; j++) dk[j] = exp2fx(-PD[pi][j] * mk * isr);
    }
    if (al == 0) { ff[2] = mtof(nt + 4.0f) * isr; ff[3] = mtof(nt + 7.0f) * isr; ff[4] = 2.0f * f0; }
    if (al == 2) for (j = 0; j < 5; j++) ff[j] = f0 * PR[j];
    if (al == 4) { f32 r = mtof(nt - 12.0f) * isr; ff[0] = r; ff[1] = r * 1.007f; ff[2] = r * 0.5f; }
    for (j = 0; j < 5; j++) ff[j] = minf(ff[j], 0.45f);
    f20 = 2.0f * ff[0]; f21 = 2.0f * ff[1];

    for (i = 0; i < n; i++) {
        f32 y = 0.0f, x, sv;
        switch (al) {
        case 0:                                  /* peaceful harmonies: root, a major third and fifth, soft */
            y = 0.35f * (tsinp(v->ph[0]) + tsinp(v->ph[1])) + 0.12f * tsinp(v->ph[0] * 2.0f) + 0.3f * (tsinp(v->ph[2]) + tsinp(v->ph[3])) +
                0.2f * tsinp(v->ph[4]);
            break;
        case 2: case 3:                          /* the pan's modes, a piano's partials; both die away */
            if (al == 2) {
                for (j = 0; j < 5; j++) {
                    f32 am = v->s[8 + j];
                    y += am * tsinp(v->ph[j]);
                    v->s[8 + j] = am * dk[j];
                }
                y *= 0.4f;
            } else {
                y = v->s[8] * (tsinp(v->ph[0]) + 0.7f * tsinp(v->ph[1])) + v->s[9] * (tsinp(v->ph[0] * 2.0f) + 0.6f * tsinp(v->ph[1] * 2.0f)) +
                    v->s[10] * tsinp(v->ph[0] * 3.0f) + v->s[11] * tsinp(v->ph[0] * 4.0f);
                y *= 0.55f;
            }
            if (pi) for (j = 0; j < 4; j++) v->s[8 + j] *= dk[j];   /* (the piano's fifth partial is never sounded) */
            if (v->s[13] > 1e-5f) {              /* the knock is gone in ~20 ms: no noise after that */
                y += 0.7f * v->s[13] * noise_s(&v->u[0]);
                v->s[13] *= mdk;
            } else v->s[13] = 0.0f;
            break;
        case 4:                                  /* the rumble: saws shaken by slow noise */
            v->s[4] += 0.002f * (noise_s(&v->u[1]) - v->s[4]);
            y = (saw_bl(v->ph[0], ff[0]) + saw_bl(v->ph[1], ff[1]) + 0.8f * saw_bl(v->ph[2], ff[2])) * (0.5f + 12.0f * v->s[4]) * 0.4f;
            break;
        case 5: {                                /* a looped soap slap: noise through a resonator on the key, sweeping down */
            f32 e = v->s[12], hv, F = minf(H1_TAU * f0 * (1.0f + 2.2f * e), 1.0f);
            v->s[12] = e * sdec;
            v->s[11] += lr;
            if (v->s[11] >= 1.0f) { v->s[11] -= 1.0f; v->s[12] = 1.0f; }
            hv = noise_s(&v->u[0]) * (0.3f + e) - v->s[9] - 0.15f * v->s[13];
            v->s[13] += F * hv;
            v->s[9] += F * v->s[13];
            y = 0.35f * v->s[13] + 0.3f * e * e * tsinp(v->ph[4]);
            v->ph[4] = fractf(v->ph[4] + f0 * (2.0f + 3.0f * e));
            break;
        }
        default: {                               /* the "organ sample", synthesized: two grains that overlap, repeat and slide */
            f32 ga = tsinp(v->s[11] * 0.5f), wa = ga * ga, gp = v->s[11] + gstep, p0 = v->ph[0] * 2.0f, p1 = v->ph[1] * 2.0f;
            if (p0 >= 1.0f) p0 -= 1.0f;          /* ph is in 0..1 */
            if (p1 >= 1.0f) p1 -= 1.0f;
            y = wa * (0.65f * opulse(v->ph[0], ff[0], duty, dc) + oct * opulse(p0, f20, 0.5f, 0.0f)) +
                (1.0f - wa) * (0.65f * opulse(v->ph[1], ff[1], duty, dc) + oct * opulse(p1, f21, 0.5f, 0.0f));   /* sin^2 + cos^2 = 1 */
            if (gp >= 1.0f) { gp -= 1.0f; v->ph[0] = fractf(v->ph[1] + noise_s(&v->u[1]) * jm); }
            else if (v->s[11] < 0.5f && gp >= 0.5f) v->ph[1] = fractf(v->ph[0] + noise_s(&v->u[1]) * jm);
            v->s[11] = gp;
            if (al == 6) {                       /* a trap gate chops it */
                v->s[12] += 8.0f * isr; if (v->s[12] >= 1.0f) v->s[12] -= 1.0f;
                v->s[13] += 0.004f * ((v->s[12] < 0.6f ? 1.0f : 0.0f) - v->s[13]);
                y *= 0.15f + 0.85f * v->s[13];
            }
        }
        }
        if (nz > 0.0f) y += nz * noise_s(&v->u[0]);
        y *= g0;
        g0 += dg;
        v->s[0] += lpk * (y - v->s[0]);          /* a small speaker: the tone, and no lows */
        v->s[7] += lpk * (v->s[0] - v->s[7]);
        v->s[3] += hpk * (v->s[7] - v->s[3]);
        v->s[2] += hr;
        if (v->s[2] >= 1.0f) {                   /* the resampler's rate and depth (the drive only where it samples) */
            v->s[2] -= 1.0f;
            x = softclip((v->s[7] - v->s[3]) * drv) * norm;
            v->s[1] = (f32)ifloor(x * lev + 0.5f) * ilev;
        }
        sv = v->s[1];
        if (se > 1e-4f) {                        /* the 808 (not when inaudible), shaped every other sample and held */
            if (!(i & 1)) sub = softclip(tsinp(v->ph[5]) * 2.2f);
            sv += se * sub;
        }
        out[i] = sv * og;
        v->ph[0] += ff[0]; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
        v->ph[1] += ff[1]; if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
        for (j = 2; j < np; j++) { v->ph[j] += ff[j]; if (v->ph[j] >= 1.0f) v->ph[j] -= 1.0f; }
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
    {2.0f, 1.0f, 2.0f, 3.0f, 60.0f, 0.90f, 0.0f, 0.5f, 0.0f, 1.0f},     /* SENTADO: calm, a day going round */
    {3.0f, 3.5f, 8.0f, 7.0f, 160.0f, 0.95f, 0.0f, 0.6f, 0.0f, 0.0f},    /* MEREZCO: a pit */
    {3.0f, 1.0f, 3.0f, 4.0f, 100.0f, 0.80f, 0.5f, 1.0f, 0.0f, 0.0f},    /* COMODIG: hats, the steel drum */
    {2.0f, 1.0f, 2.0f, 3.0f, 90.0f, 0.80f, 0.0f, 0.8f, 1.0f, 0.0f},     /* HONESTO: piano keys */
    {3.0f, 1.2f, 3.0f, 3.0f, 70.0f, 0.75f, 0.0f, 2.0f, 0.0f, 0.0f},     /* EXIGES: the rumble */
    {2.0f, 1.0f, 2.0f, 3.0f, 60.0f, 0.90f, 0.0f, 0.5f, 0.0f, 0.0f},     /* CAYENDO: bubbles */
    {2.0f, 2.0f, 5.0f, 5.0f, 120.0f, 0.95f, 0.0f, 0.9f, 0.0f, 0.0f},    /* VEN */
    {3.0f, 3.0f, 6.0f, 4.0f, 80.0f, 0.80f, 0.0f, 0.6f, 0.0f, 0.0f},     /* RUIDO: a restless crowd */
};

#define NR 4
#define CX 120.0f
#define CY 116.0f
static const uint8_t RN[3] = {14, 18, 22};       /* heads a ring */
static f32 ra[NR], rq[NR], rg[NR], pl[12], wt, bw, en;   /* rq: a ring's age in steps, so it moves in jumps */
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
 * ring through them, GRIT snaps them to a grid, the sway follows the level */
static APART void org_crowd(const VAlgo *a, f32 t, f32 det, f32 gq, f32 eq)
{
    f32 tq = flr(t * a->swr) / a->swr, jit = a->jit * (0.3f + 0.7f * eq), igq = 1.0f / gq;
    int i, k, j, idx = 0, nr = (int)(a->rings + 0.5f);
    for (i = 0; i < nr; i++) {
        f32 r0 = 66.0f + 22.0f * (f32)i, push = 0.0f;
        for (j = 0; j < NR; j++) {               /* the shove depends on the ring only: once a ring of heads */
            f32 d = (r0 - 38.0f - a->ws * rq[j]) * (1.0f / 14.0f);
            if (rq[j] < 1.4f) push += rg[j] * a->push * exp2fx(-d * d * 1.44f) * (1.0f - rq[j] * 0.7f);
        }
        push = flr(push + 0.5f);
        for (k = 0; k < RN[i]; k++, idx++) {
            f32 h = hashf((uint32_t)idx), h2 = hashf((uint32_t)idx + 500u), an, r, x, y, c, s, al;
            an = ((f32)k + 0.5f * (f32)(i & 1)) / (f32)RN[i] + (h - 0.5f) * det * 0.5f / (f32)RN[i];
            r = r0 + (h2 - 0.5f) * det * 14.0f + push;
            c = cos_turns(an); s = sin_turns(an);
            x = CX + r * c + jit * tsin(tq * 0.3f + h);
            y = CY + r * s + jit * tsin(tq * 0.37f + h2 * 1.7f + 0.25f);
            x = flr(x * igq + 0.5f) * gq;
            y = flr(y * igq + 0.5f) * gq;
            al = minf(1.0f, a->dim + 0.04f * push);
            g_line(x + s * 4.0f, y - c * 4.0f, x - s * 4.0f, y + c * 4.0f, 5.8f, al * 0.8f);
            g_disc(x, y, 4.0f, al);
            if (h2 < a->hat) g_ring(x, y, 6.2f, 1.0f, al * 0.7f);
        }
    }
}

/* the cart: bellows on the back (folds open and shut), a barrel of pins, twelve pipes lit by the notes, and the crank */
static APART void org_cart(f32 det, f32 wz, f32 crank)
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
    for (i = 0; i < 12; i++)                                              /* (a square is cheaper than a disc at this size) */
        g_rect(flr(CX - 24.0f + 48.0f * hashf((uint32_t)i + 900u)), flr(CY - 5.0f + 2.5f * (hashf((uint32_t)i + 950u) - 0.5f) * 2.0f), 2.0f, 2.0f, 0.7f);
    for (i = 0; i < 12; i++) {
        f32 lit = flr(pl[i] * 4.0f) * 0.25f;
        g_disc(CX - 28.0f + 5.1f * (f32)i + (hashf((uint32_t)i + 700u) - 0.5f) * det * 3.0f, CY + 12.0f + (hashf((uint32_t)i + 800u) - 0.5f) * det * 6.0f, 2.2f, 0.7f + 0.3f * lit);
    }
    g_ring(ax, ay, 13.0f, 1.0f, 0.5f);
    g_disc(ax, ay, 3.0f, 0.8f);
    g_line(ax, ay, ax + 13.0f * cos_turns(crank), ay + 13.0f * sin_turns(crank), 2.4f, 0.8f);
    g_disc(ax + 13.0f * cos_turns(crank), ay + 13.0f * sin_turns(crank), 3.0f, 0.95f);
}

/* the source: a steel drum's rim and note fields (COMODIG, lit by the notes), soap bubbles drifting up (CAYENDO) */
static APART void org_source(int al, f32 t)
{
    int i;
    if (al == 2) {
        g_ring(34.0f, 206.0f, 20.0f, 1.5f, 0.85f);
        for (i = 0; i < 5; i++) {
            f32 an = (f32)i * 0.2f;
            g_ring(34.0f + 11.0f * cos_turns(an), 206.0f + 11.0f * sin_turns(an), 4.5f, 1.0f, 0.5f + 0.4f * flr(pl[(i * 2) % 12] * 4.0f) * 0.25f);
        }
    } else if (al == 5) {
        for (i = 0; i < 5; i++) {
            f32 u = fractf(t * 0.12f + 0.2f * (f32)i);
            g_ring(30.0f + 44.0f * (f32)i + 8.0f * tsin(u * 2.0f + (f32)i), flr((230.0f - 210.0f * u) * 0.5f) * 2.0f, 4.0f + 3.0f * (f32)(i & 1), 1.0f, 0.7f * (1.0f - u));
        }
    }
}

/* the battery: the day's takings, a stack of six coins in the corner; on USB power another one drops onto it */
static APART void org_coins(const Vis *vis)
{
    f32 br, n, q, top, v;
    int i, full;
    if (vis->batt < 0.0f) return;
    br = batt_blink(vis);
    n = 6.0f * sat(vis->batt);
    full = (int)(n + 0.5f);
    g_mode(G_PAINT);                             /* a clear patch of street */
    g_rect(205.0f, 186.0f, 34.0f, 52.0f, 0.0f);
    g_mode(G_MAX);
    for (i = 0; i < 6; i++) {
        f32 y = 231.0f - 7.0f * (f32)i;
        if (i < full) {
            g_ellipse(222.0f, y, 13.0f, 4.0f, 0.0f, 0.75f * br);
            g_ellipse(222.0f, y - 1.0f, 13.0f, 3.5f, 1.2f, br);
        } else
            g_ellipse(222.0f, y, 12.0f, 3.0f, 1.0f, i ? 0.22f : 0.7f * br);   /* where one is missing */
    }
    if (vis->batt_usb) {
        q = fractf(vis->t * 0.9f);
        v = (f32)(int)(q * q * 8.0f) * 0.125f;
        top = 231.0f - 7.0f * (f32)full;
        g_ellipse(222.0f, lerpf(166.0f, top, v), 9.0f, 6.0f - 3.0f * v, 2.0f, 1.0f);
        g_line(222.0f, lerpf(166.0f, top, v) - 10.0f, 222.0f, lerpf(166.0f, top, v) - 17.0f, 1.2f, 0.6f);
    }
}

static SMALL void org_draw(const Vis *vis)
{
    int al = iclamp(vis->algo, 0, 7);
    const VAlgo *a = &VA[al];
    f32 dt = vis->dt, t = vis->t, wz = vis->k[0], bd = vis->k[1], grit = vis->k[2], lo = vis->k[3], lvl = 0.0f, eq;
    f32 gq = 1.0f + flr(grit * 5.99f), sp;
    int i, j;

    if (vis->fresh) {
        seen = vis->notes;
        wt = bw = en = 0.0f;
        rn = 0;
        for (i = 0; i < NR; i++) ra[i] = rq[i] = 99.0f;
        for (i = 0; i < 12; i++) pl[i] = 0.0f;
    }
    for (i = 0; i < NVOICE; i++)
        if (vis->v[i].on) lvl = maxf(lvl, vis->v[i].env);
    en += (lvl - en) * minf(1.0f, dt * 6.0f);
    eq = flr(en * 4.0f) * 0.25f;
    if (en > 0.03f) {
        wt += dt * (1.2f + 1.5f * en);
        bw += dt * 1.8f;
        wt -= flr(wt); bw -= flr(bw);            /* both are periodic: keep them small so the float stays fine over hours */
    }
    if (vis->notes != seen) {                    /* a note: a ring leaves the cart, its pipe lights */
        seen = vis->notes;
        ra[rn] = rq[rn] = 0.0f;
        rg[rn] = 0.6f + 0.4f * lvl;
        rn = (rn + 1) % NR;
        pl[((int)vis->last_pitch % 12 + 12) % 12] = 1.0f;   /* a negative pitch must not index below the array */
    }
    sp = maxf(3.0f, a->ws * (1.0f / 22.0f));     /* a ring jumps about 22 px at a time, not every frame: it repaints only then */
    for (i = 0; i < NR; i++) { ra[i] += dt; rq[i] = flr(ra[i] * sp) / sp; }
    for (i = 0; i < 12; i++) pl[i] = maxf(0.0f, pl[i] - dt * 2.5f);

    if (a->sun > 0.0f) {                         /* all day: a shadow that goes round */
        f32 an = flr(t * (1.0f / 1.5f)) * (1.0f / 40.0f);
        g_beam(CX, CY, CX + 170.0f * cos_turns(an), CY + 170.0f * sin_turns(an), 12.0f, 36.0f, 0.2f, 0.05f, 1.0f);
    }
    org_crowd(a, t, bd, gq, eq);
    for (j = 0; j < NR; j++) {                   /* the bass: a ring out of the cart */
        f32 al2;
        f32 rr = 38.0f + a->ws * rq[j];
        if (rq[j] >= 1.4f || rr > 178.0f) continue;   /* off the panel: 172 px to the far corner */
        al2 = 0.6f * lo * a->ring * (1.0f - rq[j] * 0.7f);
        if (al2 > 0.12f) g_ring(CX, CY, rr, 1.0f + 2.0f * lo, al2);
    }
    org_cart(bd, wz, flr(wt * 12.0f) * (1.0f / 12.0f));
    org_source(al, t);
    org_coins(vis);
    if (a->keys > 0.0f)
        for (i = 0; i < 12; i++) g_rect(36.0f + 14.0f * (f32)i, 224.0f, 12.0f, 12.0f, 0.7f + 0.25f * flr(pl[i] * 4.0f) * 0.25f);
}

const InstDef inst_organillo = {
    "CALLEJERO",
    {250, 168, 56},
    {"WARP", "BODY", "GRIT", "808"},
    {"BANCO", "DIGNO", "BUTACA", "VERDAD", "RECLAMO", "OTONO", "ACERCA", "BULLA"},
    {{50, 40, 50, 25}, 0, {3, 55, 100, 70}, {0, 55, 0, 0}, {12, 4, 38, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.14f,
    org_block, org_note, org_render, 0, org_draw,
};
