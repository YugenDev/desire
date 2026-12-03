/* DIABLO: inspired by CA7RIEL & Paco Amoroso, "BAÑO MARÍA" (2024). The album is "digital underground": glitched-out
 * production, screaming synths, crashing industrial beats, trap, reggaeton, electropop and punk energy, with a
 * futurist streak ("Dumbai"), a phone-flashlight ballad ("Pirlo") and "Diablo". The sound here is a screaming
 * oscillator through drive, a bit-crusher, a pitch dive and an inharmonic ring modulator. The picture is the duo in
 * a bathtub / jacuzzi (the merch, the Lollapalooza jacuzzi), floating as an angel (halo) and a devil (horns),
 * with bubbles rising; generic shapes only.
 *
 *   K1 SCREAM  drive into the clipper, harder and brighter   the scream: sparks and a hotter water
 *   K2 CRUSH   bit and sample-rate reduction                  the picture glitches: more torn bars
 *   K3 DIVE    a pitch scoop down into the note               the bubbles rise faster
 *   K4 METAL   inharmonic ring modulation                     the bathroom tiles ring
 *
 * Algorithms are album tracks: DUMBAI detuned saw pirates, PIRLO a soft FM ballad, SUPERSO (Supersonico) a hard-synced
 * screaming saw, SHEESH a stuttering pulse with random leaps, GANGSTA (Baby Gangsta) a dropping trap 808 sub, DIOSA
 * (Mi Diosa) a plucked reggaeton FM stab, PUEDE (La Que Puede Puede) a clipped punk power chord, DIABLO industrial clang.
 * The ink is red: the angel and devil staging is red and white.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[8] = {0.5f, 0.7f, 0.55f, 0.6f, 0.8f, 0.75f, 0.5f, 0.6f};
static const f32 DRV[8] = {1.5f, 1.0f, 1.2f, 1.2f, 1.8f, 1.0f, 4.0f, 1.5f};   /* drive with SCREAM at 0 */
static const f32 LEAP[6] = {0.0f, 12.0f, 7.0f, -12.0f, 5.0f, 19.0f};              /* the glitch's jumps, in semitones */

static inline uint32_t hsh(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
}

static void diablo_block(const Blk *b) { (void)b; }

static void diablo_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0xD1AB10C0u + v->idx * 7919u;
    v->s[0] = v->s[1] = 0.0f;                    /* crusher: held value and counter */
    v->s[5] = -1.0f;                             /* glitch slice */
    v->s[6] = 1.0f;                              /* glitch pitch multiple */
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        v->ph[1] = v->r1 * 0.3f;
    }
}

static void diablo_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i;
    f32 scr = b->k[0], cr = b->k[1], dv = b->k[2], mt = b->k[3], age = v->age, vl = (f32)v->vel * (1.0f / 127.0f);
    f32 pitch = v->pitch + b->bend + 12.0f * dv * exp2fx(-age * 14.0f);
    f32 d = minf(mtof(pitch) * b->isr, 0.3f), nrm = LEVEL[algo], drv = (DRV[algo] + scr * 10.0f) * (0.6f + 0.5f * vl);
    f32 pa = v->ph[0], pb = v->ph[1], pc = v->ph[2], pd = v->ph[3], pe = v->ph[4];
    f32 am = exp2fx(-age * 5.0f), idx, hp = 1.0f + cr * cr * 28.0f, q = exp2fx(11.0f - 9.0f * cr), iq = 1.0f / q;
    f32 vib = 1.0f, ratio = 3.0f, comp = 1.0f - 0.3f * scr;
    int crush = cr > 0.02f;

    if (algo == 3) {                             /* a new slice every 1/13 s: a new leap */
        int sl = (int)(age * 13.0f);
        if (sl != (int)v->s[5]) {
            v->s[5] = (f32)sl;
            v->s[6] = exp2fx(LEAP[hsh((uint32_t)sl + v->u[0]) % 6u] * (1.0f / 12.0f));
        }
        d = minf(d * v->s[6], 0.3f);
        nrm *= fractf(age * 13.0f) < 0.7f ? 1.0f : 0.0f;
    }
    if (algo == 1) vib = 1.0f + 0.004f * tsin(age * 5.5f) * sat(age * 2.0f);
    if (algo == 4) d = minf(d * 0.5f * (1.0f + 2.5f * exp2fx(-age * 40.0f)), 0.3f);
    if (algo == 2) ratio = 2.0f + 6.0f * (0.5f + 0.5f * tsin(age * 0.7f));
    idx = algo == 1 ? 0.15f + 0.7f * exp2fx(-age * 3.0f) : 0.4f + 2.5f * am * am;
    d *= vib;

    for (i = 0; i < n; i++) {
        f32 x, nz = noise_s(&v->u[0]);
        switch (algo) {
        case 0:
            x = (saw_bl(pa, d) + saw_bl(pb, d * 1.0075f) + saw_bl(pc, d * 0.9925f)) * 0.33f + pulse_bl(pd, d * 0.5f, 0.5f) * 0.25f;
            break;
        case 1: x = 0.6f * tsin(pa + idx * tsin(pb)) + 0.3f * tsin(pc) + 0.15f * tsin(pa * 2.0f); break;
        case 2: x = (2.0f * pb - 1.0f) * 0.5f + saw_bl(pa, d) * 0.3f; break;
        case 3: x = pulse_bl(pa, d, 0.25f) * 0.6f; break;
        case 4: x = tsin(pa) * 0.9f + 0.2f * nz * exp2fx(-age * 60.0f); break;
        case 5: x = tsin(pa + idx * tsin(pb)) * (0.3f + 0.7f * am) + 0.4f * nz * exp2fx(-age * 120.0f); break;
        case 6: x = (saw_bl(pa, d) + saw_bl(pb, d * 1.4983f) + saw_bl(pc, d * 2.0f)) * 0.3f; break;
        default: x = 0.5f * tsin(pa + 1.5f * tsin(pb)) + 0.3f * tsin(pc) + 0.5f * nz * exp2fx(-age * 7.0f); break;
        }
        if (mt > 0.0f) x *= 1.0f - mt + mt * 1.6f * tsin(pe);
        x = softclip(x * drv) * comp;
        if (crush) {
            v->s[1] += 1.0f;
            if (v->s[1] >= hp) {
                v->s[1] -= hp;
                v->s[0] = (f32)ifloor(x * q + 0.5f) * iq;
            }
            x = v->s[0];
        }
        out[i] = x * nrm;
        pa += d; if (pa >= 1.0f) { pa -= 1.0f; if (algo == 2) pb = pa * ratio; }
        switch (algo) {
        case 0: pb += d * 1.0075f; pc += d * 0.9925f; pd += d * 0.5f; break;
        case 1: pb += d; pc += d * 1.003f; break;
        case 2: pb += d * ratio; break;
        case 5: pb += d * 3.0f; break;
        case 6: pb += d * 1.4983f; pc += d * 2.0f; break;
        case 7: pb += d * 1.4142f; pc += d * 2.76f; break;
        default: break;
        }
        pe += d * 2.414f;
        if (pb >= 1.0f) pb -= 1.0f;
        if (pc >= 1.0f) pc -= 1.0f;
        if (pd >= 1.0f) pd -= 1.0f;
        if (pe >= 1.0f) pe -= 1.0f;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pc; v->ph[3] = pd; v->ph[4] = pe;
}

/* ---- picture ---------------------------------------------------------------------------- */
static f32 lev_s, ripple, spark;
static uint32_t seen_n;

/* a figure's head and shoulders; the tub's front is painted over their lower part */
static APART void figure(f32 x, f32 y, f32 a)
{
    g_ellipse(x, y + 22.0f, 24.0f, 13.0f, 0.0f, a * 0.8f);
    g_disc(x, y, 14.0f, a);
}

static APART void horn(f32 x, f32 y, f32 s, f32 a)
{
    f32 p[6];
    p[0] = x - 4.0f; p[1] = y; p[2] = x + 4.0f; p[3] = y; p[4] = x + 5.0f * s; p[5] = y - 15.0f;
    g_fill(p, 3, a);
}

static APART void accent(int algo, f32 t, f32 lev, f32 cr, f32 mt, f32 beat, uint32_t seed)
{
    f32 p[12];
    int i;
    switch (algo) {
    case 0:                                      /* pirate pennants on a mast */
        g_line(24.0f, 110.0f, 24.0f, 30.0f, 1.5f, 0.8f);
        for (i = 0; i < 2; i++) {
            f32 y = 34.0f + 20.0f * (f32)i, w = 6.0f * sin_turns(t * 0.7f + (f32)i * 0.3f);
            p[0] = 25.0f; p[1] = y; p[2] = 50.0f + w; p[3] = y + 5.0f; p[4] = 25.0f; p[5] = y + 12.0f;
            g_fill(p, 3, 0.85f - 0.1f * (f32)i);
        }
        break;
    case 1:                                      /* phone flashlights from the crowd */
        for (i = 0; i < 3; i++) {
            f32 x = 30.0f + 90.0f * (f32)i;
            g_beam(x, 238.0f, x + 24.0f * sin_turns(t * 0.08f + (f32)i * 0.33f), 150.0f, 2.0f, 16.0f, 0.8f, 0.0f, 1.0f);
            g_disc(x, 236.0f, 3.0f, 0.9f);
        }
        break;
    case 2:                                      /* a screaming bolt */
        for (i = 0; i < 6; i++) {
            p[i * 2] = 150.0f + (f32)i * 15.0f;
            p[i * 2 + 1] = 22.0f + (f32)(hsh(seed + (uint32_t)i) % 24u);
        }
        g_poly(p, 6, 0, 2.0f + 2.0f * lev, 0.85f);
        break;
    case 3:                                      /* torn bars */
        for (i = 0; i < 3 + (int)(cr * 5.0f); i++) {
            uint32_t h = hsh(seed * 7u + (uint32_t)i);
            g_rect((f32)(h % 160u), 30.0f + (f32)((h >> 8) % 90u), 30.0f + (f32)((h >> 16) % 50u), 4.0f, 0.8f);
        }
        break;
    case 4:                                      /* hi-hat ticks */
        for (i = 0; i < 8; i++) {
            f32 on = (int)(beat * 8.0f) == i ? 1.0f : 0.6f;
            g_disc(40.0f + (f32)i * 22.0f, 24.0f, 2.0f + 2.0f * on, 0.6f + 0.4f * on);
        }
        break;
    case 5: {                                    /* the dembow: boom-ka, boom-ka-ka */
        static const uint8_t H[8] = {3, 1, 1, 3, 1, 1, 3, 1};
        for (i = 0; i < 8; i++) {
            f32 h = (f32)H[i] * (i == (int)(beat * 8.0f) ? 8.0f : 5.0f);
            g_rect(40.0f + (f32)i * 22.0f, 40.0f - h, 8.0f, h, 0.8f);
        }
        break;
    }
    case 6:                                      /* studs on the rim */
        for (i = 0; i < 9; i++) {
            f32 x = 62.0f + (f32)i * 14.5f;
            p[0] = x - 4.0f; p[1] = 124.0f; p[2] = x + 4.0f; p[3] = 124.0f; p[4] = x; p[5] = 112.0f - 6.0f * lev;
            g_fill(p, 3, 0.9f);
        }
        break;
    default:                                     /* cracks that spread */
        for (i = 0; i < 4; i++) {
            f32 a = 0.55f + 0.1f * (f32)i + (f32)(hsh(seed / 6u + (uint32_t)i) % 8u) * 0.004f;
            g_line(195.0f, 60.0f, 195.0f + 45.0f * cos_turns(a), 60.0f + 45.0f * sin_turns(a), 1.4f, 0.8f);
        }
        break;
    }
    if (mt > 0.05f)                              /* the tiles ring */
        g_ring(120.0f, 126.0f, 70.0f + 12.0f * sin_turns(t * 1.5f), 1.2f, 0.8f * mt);
}

static SMALL void diablo_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, nbub;
    f32 t = vis->t, dt = vis->dt, scr = vis->k[0], cr = vis->k[1], dv = vis->k[2], mt = vis->k[3], lev, bob, rise, p[8];
    uint32_t seed = (uint32_t)(t * (algo == 3 ? 8.0f : 12.0f));

    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = sat(lev_s * 2.0f);
    if (vis->fresh) { ripple = 1.0f; spark = 0.0f; seen_n = vis->notes; }
    if (vis->notes != seen_n) { seen_n = vis->notes; ripple = 0.0f; spark = minf(1.0f, spark + 0.3f + 0.5f * scr); }
    ripple = minf(1.2f, ripple + dt * 0.9f);
    spark = maxf(0.0f, spark - dt * 1.2f);
    bob = (f32)ifloor(3.0f * sin_turns(t * 0.12f) + 0.5f);
    rise = 0.05f + 0.1f * dv;

    g_glow(120.0f, 90.0f, 110.0f, 0.18f);        /* a spotlight: still */
    accent(algo, t, lev, cr, mt, vis->beat, seed);

    /* water, then the two floating figures, then the tub's front over them */
    g_ellipse(120.0f, 127.0f, 66.0f, 9.0f, 0.0f, 0.55f + 0.2f * scr);
    figure(92.0f, 106.0f + bob, 0.9f);
    figure(148.0f, 106.0f - bob, 0.75f);
    g_ellipse(92.0f, 84.0f + bob, 16.0f, 4.0f, 2.0f, 0.95f);                       /* halo */
    horn(142.0f, 94.0f - bob, -1.0f, 0.8f);                                        /* horns */
    horn(154.0f, 94.0f - bob, 1.0f, 0.8f);
    g_mode(G_PAINT);
    p[0] = 54.0f; p[1] = 128.0f; p[2] = 186.0f; p[3] = 128.0f; p[4] = 172.0f; p[5] = 196.0f; p[6] = 68.0f; p[7] = 196.0f;
    g_fill(p, 4, 0.7f);
    g_mode(G_MAX);
    g_rect(48.0f, 124.0f, 144.0f, 7.0f, 0.85f);
    g_line(70.0f, 196.0f, 66.0f, 206.0f, 3.0f, 0.7f);
    g_line(170.0f, 196.0f, 174.0f, 206.0f, 3.0f, 0.7f);
    g_mode(G_PAINT); g_line(66.0f, 150.0f, 174.0f, 150.0f, 1.5f, 0.45f); g_mode(G_MAX);
    if (ripple < 1.0f) g_ellipse(120.0f, 127.0f, 12.0f + 54.0f * ripple, 2.0f + 6.0f * ripple, 1.3f, 0.7f * (1.0f - ripple));

    /* bubbles rise from the water */
    nbub = 5 + (int)(4.0f * lev) + (int)(3.0f * spark);
    for (i = 0; i < nbub; i++) {
        f32 ph = fractf(t * (rise + 0.012f * (f32)(i & 3)) + (f32)i * 0.137f);
        f32 x = 70.0f + 100.0f * fractf((f32)i * 0.618f) + 6.0f * sin_turns(t * 0.1f + (f32)i * 0.3f);
        g_ring((f32)ifloor(x), (f32)ifloor(122.0f - 100.0f * ph), 2.0f + 2.5f * ph + (f32)(i & 1), 1.0f, 0.8f * (1.0f - 0.6f * ph));
    }
    for (i = 0; i < (int)(spark * 8.0f); i++) {  /* sparks off the scream */
        uint32_t h = hsh(seed + (uint32_t)i * 31u);
        g_disc(60.0f + (f32)(h % 120u), 100.0f - (f32)((h >> 8) % 70u), 1.0f, 0.9f);
    }
}

const InstDef inst_diablo = {
    "DIABLO",
    {255, 45, 40},
    {"SCREAM", "CRUSH", "DIVE", "METAL"},
    {"DUMBAI", "PIRLO", "SUPERSO", "SHEESH", "GANGSTA", "DIOSA", "PUEDE", "DIABLO"},
    {{45, 25, 25, 20}, 0, {0, 60, 100, 78}, {0, 55, 0, 0}, {12, 4, 38, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.5f,
    diablo_block, diablo_note, diablo_render, 0, diablo_draw,
};
