/* DIABLO: inspired by CA7RIEL & Paco Amoroso, "BAÑO MARÍA" (2024): "digital underground", glitched-out production,
 * screaming synths, crashing industrial beats, trap, reggaeton, electropop and punk energy.
 *
 * THE SOUND IS NOT THE ALBUM'S RIG. No synth, DAW or plugin is documented for BAÑO MARÍA (two research passes). What
 * is documented: producers Federico Vindver, Vibarco, Gino Borri and Sir Nolan (Rolling Stone en Español), finished in
 * two weeks in a Miami studio (Diario Correo), and a whispered Auto-Tune on "Sheesh" (Rolling Stone Argentina review).
 * So each algorithm emulates a piece of the rig co-producer Federico Vindver is reported to use IN GENERAL (MusicRadar,
 * Sound On Sound and Reverb, via search summaries, not tied to this album): Moog Grandmother, a reissued Prophet, Make
 * Noise modular, Korg MS-20, Yamaha CS-10, Behringer Neutron, Akai MPC-3000, Eventide H9 Max, Hologram Microcosm.
 * Each is a general-knowledge sketch of that gear's character, not a model of it.
 *
 *   K1 CUTOFF the filter's cutoff (and the picture's water: brighter, sparks)
 *   K2 RESO   its resonance (the tiles ring)
 *   K3 DRIVE  the stage's own push: ladder drive, poly-mod, wavefold, MPC saturation, sync sweep (the bubbles rise)
 *   K4 GLITCH Microcosm / H9: pitch leaps, stutter gate and sample-rate / bit crush (the picture tears)
 *
 *   DUMBAI  Moog Grandmother: two detuned saws, a pulse sub, a 4-pole ladder with a spring "boing"
 *   PIRLO   Prophet ballad pad: three saws with poly-mod (osc B into osc A) and a slow filter opening
 *   SUPERSO Make Noise: complex oscillator (FM sine), wavefolder and a low-pass gate, Microcosm leaps
 *   SHEESH  whispered hard-tuned voice: breath noise and a glottal pulse through stepped vowel formants
 *   GANGSTA MPC-3000: a dropping 808 sub, a short sampled stab, the click and trap-roll stutters
 *   DIOSA   Yamaha CS-10: a simple saw + PWM pulse mono lead with a quick filter pluck (dembow)
 *   PUEDE   Korg MS-20: saw into resonant high-pass then low-pass, clipped hard: the scream
 *   DIABLO  Behringer Neutron: paraphonic two oscillators with hard sync, overdrive, an H9 octave-up shift, clang
 * The ink is red: the angel and devil staging is red and white.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[8] = {0.28f, 0.95f, 0.60f, 1.73f, 0.20f, 0.33f, 0.26f, 0.34f};
static const f32 FEN[8] = {2.0f, 0.0f, 4.0f, 0.0f, 1.5f, 5.0f, 0.5f, 1.5f};      /* filter envelope depth */
static const f32 FDK[8] = {5.0f, 0.8f, 7.0f, 0.0f, 12.0f, 14.0f, 2.0f, 4.0f};     /* and its decay rate, 1/s */
static const f32 QS[8] = {1.0f, 0.5f, 0.6f, 1.0f, 0.8f, 1.0f, 1.8f, 1.0f};        /* resonance scale */
static const f32 GLW[8] = {0.5f, 0.3f, 1.4f, 1.0f, 0.0f, 0.4f, 0.6f, 0.8f};       /* pitch-leap odds */
static const f32 CRW[8] = {1.0f, 0.6f, 1.0f, 0.8f, 1.0f, 0.8f, 0.6f, 1.2f};       /* crush weight */
static const f32 STR[8] = {9.0f, 6.0f, 13.0f, 11.0f, 16.0f, 8.0f, 10.0f, 12.0f};  /* stutter rate, 1/s */
static const f32 LEAP[6] = {0.0f, 12.0f, 7.0f, -12.0f, 5.0f, 19.0f};              /* the leaps, in semitones */
static const f32 VOW[5][2] = {{730.0f, 1090.0f}, {530.0f, 1840.0f}, {270.0f, 2290.0f}, {570.0f, 840.0f}, {300.0f, 870.0f}};

static inline uint32_t hsh(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
}

static void diablo_block(const Blk *b) { (void)b; }

static void diablo_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    if (!v->u[0]) v->u[0] = 0xD1AB10C0u + v->idx * 7919u;
    v->s[4] = v->s[8] = 0.0f;                    /* crusher: held value and counter */
    v->s[5] = -1.0f;                             /* glitch slice */
    v->s[6] = 1.0f;                              /* glitch pitch multiple */
    v->s[7] = 1.0f;                              /* stutter gate */
    if (v->env < 0.001f) {
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        for (i = 0; i < 4; i++) v->s[i] = 0.0f;
        v->ph[1] = v->r1 * 0.3f;
    }
}

static void diablo_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i;
    f32 cut = b->k[0], rs = b->k[1], dr = b->k[2], gl = b->k[3], age = v->age, vl = (f32)v->vel * (1.0f / 127.0f);
    f32 pitch = v->pitch + b->bend, d, fc, q, ae = exp2fx(-age * 5.0f), nrm = LEVEL[algo], x, y, z, drv = 1.0f + 5.0f * dr;
    f32 pa = v->ph[0], pb = v->ph[1], pc = v->ph[2], pd = v->ph[3], pe = v->ph[4], aux = 0.0f, aux2, gt, hp, qn, iq;
    f32 dsub, ratio = 1.5f + 2.5f * dr, flo, fmi, fold;
    Svf f1, f2;
    int crush = gl > 0.02f, sl = (int)(age * 13.0f);

    if (sl != (int)v->s[5]) {                    /* Microcosm: a new slice every 1/13 s, maybe a new leap */
        uint32_t h = hsh((uint32_t)sl * 7u + v->u[0]);
        v->s[5] = (f32)sl;
        v->s[6] = (f32)((h >> 8) & 255u) < gl * GLW[algo] * 200.0f ? exp2fx(LEAP[h % 6u] * (1.0f / 12.0f)) : 1.0f;
    }
    d = minf(mtof(pitch) * b->isr * v->s[6], 0.3f);
    dsub = d * 0.5f * (1.0f + 2.5f * exp2fx(-age * 28.0f));
    aux2 = 0.045f + 0.015f * tsin(age * 7.0f);
    fc = 90.0f * exp2fx(7.4f * cut) * (0.35f + 0.65f * mtof(pitch) * (1.0f / 261.6f)) * (0.6f + 0.7f * vl);
    fc *= 1.0f + FEN[algo] * exp2fx(-age * FDK[algo]);
    {                                            /* with CUTOFF at the bottom the filter closed under the note and the sound went: it now */
        f32 ic = 1.0f - cut;                     /* stays a little over the note (a whisker at the middle of the knob) */
        flo = 0.6f * mtof(pitch) * ic * ic * ic;
    }
    if (algo != 1) fc += flo;
    fmi = 0.3f + 1.5f * ae;                      /* SUPERSO's FM index in turns: its sidebands must stay under Nyquist, or they fold back off the notes */
    fmi = minf(fmi, 1.25f * maxf(0.05f, ((0.5f / d - 1.0f) * 0.5f - 1.0f) * (1.0f / 6.2832f)));
    fold = minf(1.0f, 0.03f / d);                /* and so does the fold's, up high */
    fold *= fold * (0.15f + 1.1f * dr);
    q = (0.6f + 12.0f * rs * rs) * QS[algo];
    gt = fractf(age * STR[algo]) < 1.0f - 0.8f * gl ? 1.0f : 0.0f;
    hp = 1.0f + 14.0f * gl * gl * CRW[algo];
    qn = exp2fx(14.0f - 8.0f * gl * CRW[algo]);
    iq = 1.0f / qn;

    switch (algo) {
    case 0: svf_set(&f1, fc, 0.7f, b->isr); svf_set(&f2, fc, q, b->isr); aux = 0.1f * ae; break;
    case 1:
        fc = fc * (0.25f + 0.75f * (1.0f - exp2fx(-age * 1.6f))) + flo;
        svf_set(&f1, fc, 0.7f, b->isr); svf_set(&f2, fc, q, b->isr);
        break;
    case 3: {
        int vi = (int)(age * 7.0f) + (int)(v->u[0] & 3u);
        f32 sc = 0.5f + 1.5f * cut;
        svf_set(&f1, VOW[vi % 5][0] * sc, 4.0f + 30.0f * rs, b->isr);
        svf_set(&f2, VOW[(vi + 2) % 5][1] * sc, 4.0f + 30.0f * rs, b->isr);
        break;
    }
    case 6: svf_set(&f1, maxf(60.0f, fc * 0.35f), q, b->isr); svf_set(&f2, fc, q, b->isr); break;
    default: svf_set(&f1, fc, q, b->isr); svf_set(&f2, fc, q, b->isr); break;
    }

    for (i = 0; i < n; i++) {
        f32 nz = noise_s(&v->u[0]), l1, b1, l2, b2;
        switch (algo) {
        case 0:                                  /* Grandmother: saws into the drive, a 4-pole ladder, a spring boing */
            x = (saw_bl(pa, d) + saw_bl(pb, d * 1.006f)) * 0.4f + pulse_bl(pc, d * 0.5f, 0.5f) * 0.25f + aux * tsin(pe);
            x = softclip(x * drv);
            SVF_TICK(f1, v->s, x, l1, b1); SVF_TICK(f2, v->s + 2, l1, l2, b2);
            x = l2;
            break;
        case 1:                                  /* Prophet: osc B into osc A's pitch, slow filter, warm saturation */
            x = (saw_bl(pa, d * (1.0f + (0.01f + 0.08f * dr) * (2.0f * pb - 1.0f))) * 0.4f
                 + saw_bl(pb, d * (1.0f + 0.002f + 0.01f * dr)) * 0.35f + saw_bl(pc, d * (1.0f - 0.002f - 0.01f * dr)) * 0.35f);
            x = softclip(x * (1.0f + 1.5f * dr));
            SVF_TICK(f1, v->s, x, l1, b1); SVF_TICK(f2, v->s + 2, l1, l2, b2);
            x = l2;
            break;
        case 2:                                  /* Make Noise: sine FM, a wavefolder, then the low-pass gate */
            x = tsin(pa + fmi * tsin(pb));
            x = tsin(x * fold) * (0.3f + 0.7f * ae);
            SVF_TICK(f1, v->s, x, l1, b1);
            x = l1;
            break;
        case 3:                                  /* whisper: breath and a glottal pulse through stepped vowels */
            y = nz * (1.0f - 0.5f * dr) + pulse_bl(pa, d, 0.15f) * (0.15f + 1.2f * dr);
            SVF_TICK(f1, v->s, y, l1, b1); SVF_TICK(f2, v->s + 2, y, l2, b2);
            x = (b1 * f1.k + 0.6f * b2 * f2.k) * 1.6f;
            break;
        case 4:                                  /* MPC-3000: 808 sub, a short stab, the click */
            x = tsin(pa) * 0.9f + 0.4f * nz * exp2fx(-age * 200.0f);
            x += (pulse_bl(pb, d, 0.3f) + pulse_bl(pc, d * 1.1892f, 0.3f) + saw_bl(pd, d * 1.4983f)) * 0.2f * exp2fx(-age * 10.0f);
            x = softclip(x * drv);
            SVF_TICK(f1, v->s, x, l1, b1);
            x = l1;
            break;
        case 5:                                  /* CS-10: saw + pulse with PWM, a plucked low-pass */
            z = 0.5f - 0.35f * dr * (0.5f + 0.5f * tsin(age * 3.0f));
            x = saw_bl(pa, d) * 0.5f + pulse_bl(pb, d, z) * 0.5f;
            x = softclip(x * (1.0f + 3.0f * dr));
            SVF_TICK(f1, v->s, x, l1, b1); SVF_TICK(f2, v->s + 2, l1, l2, b2);
            x = l2;
            break;
        case 6:                                  /* MS-20: high-pass then low-pass, both resonant, then hard clipping */
            x = softclip((saw_bl(pa, d) * 0.5f + pulse_bl(pb, d * 0.5f, 0.35f) * 0.4f) * drv);
            SVF_TICK(f1, v->s, x, l1, b1);
            y = x - f1.k * b1 - l1;
            SVF_TICK(f2, v->s + 2, y, l2, b2);
            x = softclip(l2 * 2.0f);
            break;
        default:                                 /* Neutron: two oscillators, hard sync, overdrive, an octave-up shift */
            x = saw_bl(pa, d) * 0.5f + pulse_bl(pb, d, 0.5f) * 0.4f + saw_bl(pc, d * 2.0286f) * 0.25f + 0.25f * nz * exp2fx(-age * 9.0f);
            x = softclip(x * drv);
            SVF_TICK(f1, v->s, x, l1, b1);
            x = l1;
            break;
        }
        v->s[7] += (gt - v->s[7]) * 0.01f;       /* the stutter gate, eased */
        x *= v->s[7];
        if (crush) {
            v->s[8] += 1.0f;
            if (v->s[8] >= hp) { v->s[8] -= hp; v->s[4] = (f32)ifloor(x * qn + 0.5f) * iq; }
            x = v->s[4];
        }
        out[i] = x * nrm;
        switch (algo) {
        case 0: pa += d; pb += d * 1.006f; pc += d * 0.5f; pe += aux2; break;
        case 1: pa += d; pb += d * (1.002f + 0.01f * dr); pc += d * (0.998f - 0.01f * dr); break;
        case 2: pa += d; pb += d * 2.0f; break;
        case 4: pa += dsub; pb += d; pc += d * 1.1892f; pd += d * 1.4983f; break;
        case 5: pa += d; pb += d; break;
        case 6: pa += d; pb += d * 0.5f; break;
        case 7:
            pa += d; pb += d * ratio; pc += d * 2.0286f;
            if (pa >= 1.0f) pb = 0.0f;           /* hard sync */
            break;
        default: pa += d; break;
        }
        if (pa >= 1.0f) pa -= 1.0f;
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
    f32 t = vis->t, dt = vis->dt, scr = vis->k[0], mt = vis->k[1], dv = vis->k[2], cr = vis->k[3], lev, bob, rise, p[8];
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
    "SIMMER",
    {255, 45, 40},
    {"CUTOFF", "RESO", "DRIVE", "GLITCH"},
    {"OASIS", "VOLANTE", "SONICO", "ASOMBRO", "BANDIDO", "DIVA", "QUIZAS", "CUERNOS"},
    {{45, 25, 25, 20}, 0, {0, 60, 100, 78}, {0, 55, 0, 0}, {12, 4, 38, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.5f,
    diablo_block, diablo_note, diablo_render, 0, diablo_draw,
};
