/* FREQUENCY: inspired by Sylvan Esso, "Free Love" (2020). Sylvan Esso (Amelia Meath, Nick Sanborn) printed parts
 * through a 1/8-inch radio transmitter into an old boombox Meath found instead of to tape: "Almost every song on
 * Free Love has it" (MusicRadar, "career in gear"). Every algorithm here goes through that print (RADIO).
 * Each algorithm emulates one piece of gear, VERIFIED on the album first (MusicRadar), then general/weak ones:
 *   FREQ   Make Noise Phonogene, a granular tape-music module, on "Frequency"       (verified)
 *   WHATIF Ableton's built-in vocoder with Saturator on "What If"                   (verified)
 *   EASY   a tiny Hyve touch synthesizer on "Make It Easy"                          (verified)
 *   RING   Roland Juno ("I've had a Juno forever", Tape Op)                         (general, not tied to a song)
 *   FERRIS a duophonic Buchla: complex oscillator, wavefolder, low-pass-gate pluck  (general, Tape Op)
 *   NUMB   Korg DVP-1 vocoder, a fixed-formant robot choir                          (general, Equipboard)
 *   ROOFTOP Korg Volca Beats style pitched drum hits                                (general, weak)
 *   RUNAWAY Moog Matriarch paraphonic saws, sync and ladder filter                  (general, weak)
 * The circuits are rebuilt from what such gear is known to do, not copied from it.
 *
 *   K1 SHAPE   Gene-size, formant shift, wave, cutoff, ratio, vowel, decay    the transmit waves spread wider
 *   K2 MOTION  grain rate, syllables, touch, PWM, ping decay, talk, hit rate  the waves travel faster
 *   K3 PUSH    Morph spread, Saturator, glide and press, env, fold, ensemble  the waves grow thicker
 *   K4 RADIO   the radio print: a band-limited boombox speaker, AM hiss and   static in the sky, hiss
 *              detune drift, transmitter compression (on every algorithm)
 * The picture is that print: a small transmitter on a tower beams to an old boombox on a rooftop at night
 * ("Rooftop Dancing"): waves, a tuning needle that follows the notes, a cassette window, a skyline.
 * (Hidden: five notes down at once, the boombox bounces, the needle scans the dial and it beams back.)
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LV[NALGO] = {0.59f, 0.40f, 0.61f, 0.40f, 1.1f, 0.31f, 0.53f, 0.45f, 0.0f};
static const f32 VOW[5][4] = {{800, 1150, 2900, 3900}, {400, 1600, 2700, 3300}, {350, 1700, 2700, 3300},
                              {450, 800, 2830, 3500}, {325, 700, 2530, 3500}};    /* a e i o u: four formants */
static const f32 VG[4] = {1.0f, 0.7f, 0.45f, 0.3f};
static const int8_t PS[8] = {0, 12, -12, 7, 5, 19, -5, 24};    /* grain pitch shifts, the calm ones first */
static const uint8_t PAT[8] = {0, 1, 0, 2, 0, 1, 3, 2};        /* drum hits: tom, clave, tom, clap, tom, clave, hat, clap */

static void fq_block(const Blk *b) { (void)b; }

static void fq_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    if (!v->u[0]) v->u[0] = 0xF3221550u + v->idx * 7919u;
    if (!v->u[1]) v->u[1] = 0x5EED1234u + v->idx * 104729u;
    if (v->env < 0.001f) {
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        for (i = 0; i < 14; i++) v->s[i] = 0.0f;
        v->ph[4] = 1.0f;
        v->u[2] = 0xFFFFFFFFu;               /* ROOFTOP: hit 0 never differed from u[2]=0, so the first hit stayed silent */
    }
}

static void fq_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i, j;
    f32 sp = clampf(b->k[0], 0.0f, 1.0f), mo = b->k[1], pu = b->k[2], rd = b->k[3], age = v->age, vf = VEL_FM(v);
    f32 pitch = v->pitch + b->bend + rd * (0.13f * tsin(age * 0.8f + v->r1) + 0.07f * tsin(age * 4.3f + v->r2));
    f32 *p = v->ph, *s = v->s, am = 1.0f, a0 = s[8], da, d, d1, d2, d3, fc = 0.0f, sg = 0.0f, fm = 0.0f;
    f32 gl = 1.0f, gr = 1.0f, ka = 0.0f, kp = 0.0f, lf = 0.0f, mr = 1.0f;
    f32 khp = 0.001f + 0.02f * rd, klp = 1.0f - 0.55f * rd, mk = 1.0f + 0.8f * rd, cg = 2.5f * rd, hs = 0.05f * rd;
    int i0 = 0, i1 = 0, ty = 0, wr;
    Svf f[4];

    d = minf(mtof(pitch) * b->isr, 0.3f);
    d1 = d; d2 = d * 1.004f; d3 = d * 0.5f;
    switch (algo) {
    case 0:                                      /* Phonogene: grains of the note, a gene-size, a morph of pitches */
        gr = (2.5f + 20.0f * mo) * b->isr;
        gl = 0.5f / (0.15f + 0.85f * sp);
        am = 0.9f;
        d1 = d2 = d3 = 0.0f;
        break;
    case 1:                                      /* Ableton vocoder: a saw through four bands, a voice that talks */
        sg = age * (1.2f + 5.0f * mo);
        i0 = ((int)sg * 3 + v->idx) % 5; i1 = (i0 + 3) % 5; fm = smooth01(fractf(sg));
        for (j = 0; j < 4; j++)
            svf_set(&f[j], (VOW[i0][j] + (VOW[i1][j] - VOW[i0][j]) * fm) * (0.7f + 0.9f * sp), 5.0f, b->isr);
        am = 0.75f + 0.25f * (1.0f - fm);
        d2 = d * 1.006f;
        break;
    case 2:                                      /* Hyve: sine and triangle, the swell of a touch, a glide in */
        lf = 0.55f + 0.45f * tsin(age * (0.4f + 3.0f * mo) + v->r1);
        am = (1.0f - exp2fx(-age * (3.0f + 6.0f * mo))) * (0.5f + 0.5f * lf);
        pitch -= 5.0f * pu * exp2fx(-age * (2.0f + 6.0f * mo));
        d = minf(mtof(pitch) * b->isr, 0.3f);
        d1 = d; d2 = d * 1.4983f; d3 = d * 2.0f;
        break;
    case 3:                                      /* Juno: saw, PWM pulse, sub, a 24 dB low-pass, a chorus */
        lf = tsin(age * (0.3f + 5.0f * mo));
        fc = 250.0f * exp2fx(1.5f + 4.5f * sp) * (1.0f + 3.0f * pu * exp2fx(-age * 5.0f));
        svf_set(&f[0], fc, 0.9f + 2.0f * pu, b->isr);
        svf_set(&f[1], fc, 0.7f, b->isr);
        d2 = d * (1.0f + 0.003f + 0.004f * lf * mo);
        break;
    case 4:                                      /* Buchla: complex oscillator, a fold, a low-pass gate that rings */
        sg = 1.5f + 10.0f * (1.0f - mo);
        am = 0.6f * exp2fx(-age * sg * 3.0f) + 0.4f * exp2fx(-age * sg);
        svf_set(&f[0], 150.0f + 9000.0f * am, 0.8f, b->isr);
        mr = 1.0f + 3.5f * sp;
        d2 = d * mr; d3 = 0.0f;
        break;
    case 5:                                      /* DVP-1: a choir of pulses through fixed formants, talking */
        sg = sp * 3.999f; i0 = (int)sg; fm = sg - (f32)i0;
        for (j = 0; j < 3; j++)
            svf_set(&f[j], (VOW[i0][j] + (VOW[i0 + 1][j] - VOW[i0][j]) * fm) * (1.0f + 0.1f * tsin(age * 0.7f + (f32)j)), 6.0f, b->isr);
        am = 0.35f + 0.65f * sat(2.0f * (0.5f + 0.5f * tsin(age * (1.0f + 9.0f * mo))));
        d2 = d * (1.0f + 0.002f + 0.02f * pu); d3 = d * (1.0f - 0.002f - 0.02f * pu);
        break;
    case 6:                                      /* Volca Beats: pitched hits, a tom, a clave, a clap, a hat */
        sg = 2.0f + 8.0f * mo;
        i0 = (int)(age * sg);
        if ((uint32_t)i0 != v->u[2]) { v->u[2] = (uint32_t)i0; p[5] = 0.0f; p[3] = 0.0f; s[4] = s[5] = 1.0f; s[2] = 0.0f; }
        ty = PAT[i0 & 7];
        ka = exp2fx(-(5.0f + 40.0f * (1.0f - sp)) * b->isr * (ty == 3 ? 3.0f : 1.0f));
        kp = exp2fx(-45.0f * b->isr);
        svf_set(&f[0], ty == 2 ? 1200.0f + 800.0f * sp : 5000.0f, 3.0f, b->isr);
        d1 = d2 = d3 = 0.0f;
        break;
    default:                                     /* Matriarch: saws and a square, sync, a ladder with a bite */
        mr = 1.0f + 2.5f * mo * (1.0f + 0.5f * tsin(age * 0.7f));
        fc = 200.0f * exp2fx(1.0f + 5.0f * sp) * (1.0f + 2.0f * exp2fx(-age * 3.0f));
        svf_set(&f[0], fc, 0.9f + 5.0f * pu, b->isr);
        svf_set(&f[1], fc, 0.7f, b->isr);
        d2 = minf(d * mr, 0.4f);
        break;
    }
    if (algo != 4 && algo != 6)                  /* a few ms to fade a fresh note in, not a step (a retrigger keeps its level) */
        am = minf(am, a0 + 330.0f * b->isr * (f32)n);
    da = (am - a0) / (f32)n;

    for (i = 0; i < n; i++) {
        f32 x = 0.0f, lo, bp, nz = noise_s(&v->u[0]), nl, y, e, lt = p[5];
        wr = 0;
        s[9] += (nz - s[9]) * 0.3f;
        nl = nz - s[9];
        switch (algo) {
        case 0:
            p[3] += gr;
            if (p[3] >= 1.0f) {
                p[3] -= 1.0f; p[0] = 0.0f;
                p[4] = exp2fx((f32)PS[rng_next(&v->u[1]) % (1u + (uint32_t)(pu * 7.99f)) & 7] * (1.0f / 12.0f));
            }
            p[0] += minf(d * p[4], 0.45f);
            if (p[0] >= 1.0f) p[0] -= 1.0f;
            x = (tsin(p[0]) + 0.5f * tsin(p[0] * 2.0f) + 0.3f * tsin(p[0] * 3.0f)) * (p[3] * gl < 0.5f ? tsin(p[3] * gl) : 0.0f);
            break;
        case 1:
            x = saw_bl(p[0], d1) + 0.6f * saw_bl(p[1], d2) + 0.15f * nz;
            e = 0.0f;
            for (j = 0; j < 4; j++) { SVF_TICK(f[j], &s[2 * j], x, lo, bp); e += bp * VG[j]; }
            x = softclip(e * (1.0f + 6.0f * pu)) * 0.8f;
            break;
        case 2:
            x = (tsin(p[0]) * (1.0f - sp) + (4.0f * absf(p[0] - 0.5f) - 1.0f) * sp) + 0.35f * lf * tsin(p[1])
                + pu * lf * 0.3f * tsin(p[2]);
            break;
        case 3:
            x = saw_bl(p[0], d1) * 0.5f + pulse_bl(p[0], d1, 0.5f + 0.35f * lf) * 0.4f + pulse_bl(p[2], d3, 0.5f) * 0.4f
                + 0.35f * saw_bl(p[1], d2) + nz * 0.03f;
            SVF_TICK(f[0], &s[0], x, lo, bp);
            SVF_TICK(f[1], &s[2], lo, x, bp);
            break;
        case 4:
            x = tsin(tsin(p[0] + vf * tsin(p[1])) * (0.25f + 1.2f * pu));
            SVF_TICK(f[0], &s[0], x, lo, bp);
            x = lo;
            break;
        case 5:
            x = pulse_bl(p[0], d1, 0.3f) + 0.8f * pulse_bl(p[1], d2, 0.3f) + 0.8f * pulse_bl(p[2], d3, 0.3f);
            lo = x;
            for (j = 0; j < 3; j++) { SVF_TICK(f[j], &s[2 * j], lo + 0.25f * nz, e, bp); x += bp * (j ? 0.6f : 1.0f); }
            x = (x - lo) * 0.7f;
            break;
        case 6:
            s[4] *= ka; s[5] *= kp;
            if (ty == 0) { p[3] += mtof(pitch - 12.0f) * (1.0f + 2.5f * pu * s[5]) * b->isr; x = tsin(p[3]) + 0.4f * pu * nz * s[5] * s[5]; }
            else if (ty == 1) { p[3] += d * 2.0f; x = 0.7f * tsin(p[3]) + 0.3f * tsin(p[3] * 2.4f); }
            else if (ty == 2) {
                SVF_TICK(f[0], &s[0], nz, lo, bp);
                x = bp * 3.0f * (lt < 0.036f ? 1.0f - fractf(lt * 83.3f) : s[4]);
            } else x = nl * 1.5f;
            s[2] += (1.0f - s[2]) * 0.06f;              /* a hit comes in over a third of a millisecond, not as a step */
            x *= s[4] * s[2];
            p[5] += b->isr;
            break;
        default:
            x = saw_bl(p[0], d1) * 0.4f + saw_bl(p[1], d2) * 0.4f + pulse_bl(p[2], d3, 0.5f) * 0.3f;
            SVF_TICK(f[0], &s[0], x, lo, bp);
            lo = softclip(lo * (1.0f + 2.0f * pu));
            SVF_TICK(f[1], &s[2], lo, x, bp);
            break;
        }
        /* the radio print: the amplitude, a boombox speaker's band, a compressor, AM hiss that rides under the signal */
        y = x * a0;
        s[10] += (y - s[10]) * khp; y -= s[10];
        s[11] += (y - s[11]) * klp; s[12] += (s[11] - s[12]) * klp;
        y = s[12];
        e = absf(y);
        s[13] += (e - s[13]) * (e > s[13] ? 0.01f : 0.0006f);
        y = cg > 0.0f ? y * mk / (1.0f + cg * s[13]) : y * mk;     /* no divide when RADIO is off */
        if (hs > 0.0f) y += hs * nl / (1.0f + 8.0f * s[13]);
        out[i] = y * LV[algo];
        a0 += da;
        p[0] += d1; if (p[0] >= 1.0f) { p[0] -= 1.0f; wr = 1; }
        p[1] += d2; if (p[1] >= 1.0f) p[1] -= 1.0f;
        p[2] += d3; if (p[2] >= 1.0f) p[2] -= 1.0f;
        if (wr && algo == 7) p[1] = 0.0f;
    }
    s[8] = am;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define BX 50.0f                 /* the boombox */
#define BY 148.0f
#define BW 140.0f
#define BH 52.0f
#define TX 34.0f                 /* the transmitter's antenna tip */
#define TY 52.0f
static f32 lev_s, thump, egg, nd, wt, reel, reelq;
static int egg_done, inited;
static uint32_t seen_n;

static f32 hsh(uint32_t n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return (f32)(n & 0xFFFFu) * (1.0f / 65536.0f); }

/* the night: a hazy sky, stars, towers with lit windows, the roof in front */
static APART void city(f32 qt, f32 hq)
{
    f32 sky[8] = {0, 50, 240, 50, 240, 200, 0, 200};   /* the haze starts low: the top is near black anyway */
    int i, w;
    g_fillv(sky, 4, 50.0f, 0.04f + 0.04f * hq, 200.0f, 0.2f);
    for (i = 0; i < 6; i++)
        g_disc(100.0f + 130.0f * hsh((uint32_t)i + 9u), 8.0f + 60.0f * hsh((uint32_t)i + 19u), 0.9f,
               0.3f + 0.5f * hsh((uint32_t)i * 3u + (uint32_t)(qt * 0.5f) % 4u));
    for (i = 0; i < 9; i++) {
        f32 x = 8.0f + 26.0f * (f32)i, h = i < 2 ? 112.0f : 40.0f + 60.0f * hsh((uint32_t)i + 3u);
        g_mode(G_PAINT);
        g_rect(x, 200.0f - h, 24.0f, h, 0.0f);
        g_mode(G_MAX);
        for (w = 0; w < 4; w++)
            if (hsh((uint32_t)(i * 7 + w)) > 0.5f)
                g_rect(x + 4.0f + 8.0f * (f32)(w % 3), 200.0f - h + 8.0f + 10.0f * (f32)(w / 3), 4.0f, 5.0f,
                       0.7f + 0.2f * hsh((uint32_t)(i * 7 + w) + (uint32_t)(qt * 0.3f) % 3u));
    }
    g_mode(G_PAINT);
    g_rect(0.0f, 200.0f, 240.0f, 40.0f, 0.0f);
    g_mode(G_MAX);
    g_line(0.0f, 200.5f, 240.0f, 200.5f, 2.0f, 0.8f);
    for (i = 0; i < 6; i++) g_line(10.0f + 44.0f * (f32)i, 202.0f, 4.0f + 44.0f * (f32)i, 212.0f, 1.0f, 0.4f);
}

/* the transmitter on the tallest tower: a box, a dial, a mast, a beacon */
static APART void tower(f32 lq, f32 qt, f32 en)
{
    g_rect(20.0f, 78.0f, 28.0f, 13.0f, 0.2f);
    g_poly((const f32[]){20, 78, 48, 78, 48, 91, 20, 91}, 4, 1, 1.8f, 0.9f);
    g_ring(28.0f, 84.5f, 3.5f, 1.2f, 0.8f);
    g_line(37.0f, 82.0f, 44.0f, 82.0f, 1.2f, 0.7f);
    g_line(37.0f, 86.0f, 44.0f, 86.0f, 1.2f, 0.7f);
    g_line(TX, 78.0f, TX, TY, 2.0f, 0.9f);
    g_line(TX - 6.0f, TY + 14.0f, TX + 6.0f, TY + 14.0f, 1.4f, 0.8f);
    g_line(TX - 4.0f, TY + 26.0f, TX + 4.0f, TY + 26.0f, 1.4f, 0.8f);
    g_disc(TX, TY, 3.0f + 2.0f * lq + (en > 0.0f ? 2.0f * (f32)((int)(qt * 4.0f) & 1) : 0.0f), 1.0f);
}

/* arcs travelling out of a point */
static APART void waves(f32 cx, f32 cy, f32 mid, f32 span, f32 t, f32 pu, f32 rd, f32 fade)
{
    int i, k, ns = 1 + (int)(rd * 2.0f);
    for (i = 0; i < 4; i++) {
        f32 u = fractf(t + (f32)i * 0.25f), r = 16.0f + 130.0f * u, a = (0.95f - 0.65f * u) * fade;
        for (k = 0; k < ns; k++)
            g_arc(cx, cy, r, mid - span + 2.0f * span * (f32)k / (f32)ns, mid - span + 2.0f * span * ((f32)k + 0.85f) / (f32)ns, 1.2f + 1.6f * pu, a);
    }
}

/* the boombox: handle, antenna, two speakers, the dial and its needle, the cassette window, the buttons */
static APART void box(f32 lq, f32 tq, f32 nx, f32 bob)
{
    int i;
    g_origin(0.0f, bob);
    g_mode(G_PAINT);
    g_rect(BX, BY, BW, BH, 0.0f);
    g_mode(G_MAX);
    g_poly((const f32[]){BX, BY, BX + BW, BY, BX + BW, BY + BH, BX, BY + BH}, 4, 1, 2.4f, 0.95f);
    g_poly((const f32[]){BX + 30, BY, BX + 38, BY - 14, BX + BW - 38, BY - 14, BX + BW - 30, BY}, 4, 0, 3.0f, 0.8f);
    g_line(BX + BW - 12.0f, BY, BX + BW + 14.0f, BY - 46.0f, 1.6f, 0.9f);
    g_disc(BX + BW + 14.0f, BY - 46.0f, 2.4f, 1.0f);
    for (i = 0; i < 2; i++) {
        f32 cx = i ? BX + BW - 24.0f : BX + 24.0f, cy = BY + 28.0f;
        g_ring(cx, cy, 20.0f, 2.0f, 0.95f);
        g_ring(cx, cy, 14.0f, 1.2f, 0.7f);
        g_disc(cx, cy, 5.5f + 4.0f * lq + 3.0f * tq, 0.9f);
    }
    g_rect(BX + 46.0f, BY + 6.0f, 48.0f, 10.0f, 0.22f);
    for (i = 0; i <= 8; i++) g_line(BX + 47.0f + 6.0f * (f32)i, BY + 7.0f, BX + 47.0f + 6.0f * (f32)i, BY + (i & 1 ? 10.0f : 13.0f), 1.0f, 0.75f);
    g_line(BX + 46.0f + nx * 48.0f, BY + 3.0f, BX + 46.0f + nx * 48.0f, BY + 19.0f, 1.8f, 1.0f);
    g_rect(BX + 46.0f, BY + 21.0f, 48.0f, 22.0f, 0.18f);
    g_poly((const f32[]){BX + 46, BY + 21, BX + 94, BY + 21, BX + 94, BY + 43, BX + 46, BY + 43}, 4, 1, 1.4f, 0.85f);
    for (i = 0; i < 2; i++) {
        f32 cx = BX + 58.0f + 24.0f * (f32)i, a = reelq + (f32)i * 0.13f;
        g_ring(cx, BY + 32.0f, 6.5f, 1.4f, 0.9f);
        g_line(cx + cos_turns(a) * 5.0f, BY + 32.0f + sin_turns(a) * 5.0f, cx - cos_turns(a) * 5.0f, BY + 32.0f - sin_turns(a) * 5.0f, 1.2f, 0.85f);
        g_line(cx + cos_turns(a + 0.25f) * 5.0f, BY + 32.0f + sin_turns(a + 0.25f) * 5.0f, cx - cos_turns(a + 0.25f) * 5.0f, BY + 32.0f - sin_turns(a + 0.25f) * 5.0f, 1.2f, 0.85f);
    }
    for (i = 0; i < 4; i++) g_rect(BX + 48.0f + 12.0f * (f32)i, BY + 46.0f, 9.0f, 4.0f, 0.8f);
    g_origin(0.0f, 0.0f);
}

static APART void egg_run(const Vis *vis)
{
    int i, held = 0;
    for (i = 0; i < NVOICE; i++)
        held += vis->v[i].on && vis->v[i].gate && !vis->v[i].seq;
    if (held < 2)
        egg_done = 0;
    if (held >= 5 && !egg_done && egg <= 0.0f && EGGS_ON) {
        egg_done = 1;
        egg = 1.0f;
        eng_cue(CUE_KOI);
    }
    if (egg > 0.0f)
        egg -= vis->dt * 0.14f;
}

/* the battery: the radio's signal bars under the boombox; on USB a pip climbs them */
static APART void signal_bars(const Vis *vis, f32 fade)
{
    f32 q, k;
    int i, at;
    if (vis->batt < 0.0f) return;
    q = 0.125f * (f32)ifloor(vis->batt * 40.0f + 0.5f);          /* bars, in eighths (5: full) */
    k = fade * 0.25f * (f32)ifloor(4.0f * batt_blink(vis) + 0.5f);
    at = vis->batt_usb ? (int)(vis->t * 5.0f) % 5 : -1;
    for (i = 0; i < 5; i++) {
        f32 x = 96.0f + 11.0f * (f32)i, h = 6.0f + 4.0f * (f32)i, y = 238.0f - h, f = sat(q - (f32)i);
        g_rect(x, y, 7.0f, h, 0.16f * fade);
        if (f > 0.0f) g_rect(x, 238.0f - h * f, 7.0f, h * f, 0.9f * k);
        if (i == at) g_disc(x + 3.5f, y - 4.0f, 2.5f, fade);
    }
}

static SMALL void fq_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i;
    f32 dt = vis->dt, t = vis->t, sp = vis->k[0], mo = vis->k[1], pu = vis->k[2], rd = vis->k[3];
    f32 fade = 0.3f + 0.7f * (f32)(int)(absf(2.0f * vis->algo_t - 1.0f) * 3.0f) * (1.0f / 3.0f), lev, lq, qt = (f32)(int)(t * 8.0f) * 0.125f, bob, nx, tg, wq, tq;
    f32 hq = (f32)(int)(rd * 6.0f) * (1.0f / 6.0f), sn = (f32)(int)(t * (3.0f + 12.0f * mo));

    if (vis->fresh || !inited) {
        inited = 1;
        seen_n = vis->notes;
        lev_s = egg = thump = reel = 0.0f;
        nd = 0.5f;
    }
    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = sat(lev_s * 2.5f);
    lq = (f32)(int)(lev * 5.0f) * 0.2f;
    if (vis->notes != seen_n) {
        seen_n = vis->notes;
        thump = 1.0f;
    }
    thump = maxf(0.0f, thump - dt * 5.0f);
    tq = (f32)(int)(thump * 3.0f) * (1.0f / 3.0f);                  /* the beat steps down in a few sizes */
    tg = sat((vis->last_pitch - 36.0f) * (1.0f / 60.0f));
    if (egg > 0.0f) tg = 0.5f + 0.5f * sin_turns(t * 0.35f);       /* the needle scans the dial */
    nd += (tg - nd) * minf(1.0f, dt * 6.0f);
    nx = (f32)(int)(nd * 48.0f) * (1.0f / 48.0f);
    wt = fractf(wt + dt * (0.2f + 0.7f * mo + 0.4f * lev + (egg > 0.0f ? 0.8f : 0.0f)));
    reel = fractf(reel + dt * (0.1f + 0.5f * lev + 0.4f * rd));
    reelq = (f32)(int)(reel * 12.0f) * (1.0f / 12.0f);              /* reel stays smooth, the drawn reels step */
    bob = egg > 0.0f ? -2.0f * (f32)(int)(2.0f * absf(sin_turns(t * 1.6f)) + 0.5f) : 0.0f;   /* 0, -2, -4 px */

    city(qt, hq);
    for (i = 0; i < (int)(rd * 14.0f); i++)                         /* static: speckle in the sky */
        g_disc(8.0f + 224.0f * hsh((uint32_t)(i * 3) + (uint32_t)(qt * 8.0f) * 17u), 4.0f + 120.0f * hsh((uint32_t)(i * 5 + 1) + (uint32_t)(qt * 8.0f) * 13u), 0.8f, 0.5f * fade);
    tower(lq, qt, egg);
    wq = (f32)(int)(wt * 6.0f) * (1.0f / 6.0f);                             /* the waves step, so still frames send nothing */
    waves(TX, TY, 0.134f, 0.1f + 0.14f * sp, wq, pu, rd, fade);
    if (egg > 0.0f)                                                 /* it beams back from the boombox */
        waves(BX + BW + 14.0f, BY - 46.0f + bob, 0.78f, 0.2f, 1.0f - wq, pu, rd, fade);
    box(lq, tq, nx, bob);
    signal_bars(vis, fade);

    g_origin(0.0f, bob);
    switch (algo) {
    case 0:                                                         /* FREQ: grains hop in the air */
        for (i = 0; i < 5; i++)
            g_disc(60.0f + 130.0f * hsh((uint32_t)(sn * 5.0f) + (uint32_t)i), 20.0f + 70.0f * hsh((uint32_t)(sn * 7.0f) + (uint32_t)i + 11u), 2.0f + 2.0f * sp, 0.9f * fade);
        break;
    case 1:                                                         /* WHATIF: the vocoder's bands */
        for (i = 0; i < 4; i++) {
            f32 h = 4.0f + 4.0f * (f32)(int)((2.0f + 6.0f * lq * hsh((uint32_t)(sn) * 3u + (uint32_t)i)));
            g_rect(BX + 50.0f + 11.0f * (f32)i, BY - 22.0f - h, 7.0f, h, 0.8f * fade);
        }
        break;
    case 5:                                                         /* NUMB: the choir's LEDs */
        for (i = 0; i < 8; i++)
            g_disc(BX + 30.0f + 11.0f * (f32)i, BY - 24.0f, 2.2f, (hsh((uint32_t)(sn) * 5u + (uint32_t)i) < 0.3f + 0.6f * lq ? 0.95f : 0.25f) * fade);
        break;
    case 6:                                                         /* ROOFTOP: the beat rings off the speaker */
        g_ring(BX + 24.0f, BY + 28.0f, 22.0f + 30.0f * (1.0f - tq), 1.4f, 0.8f * tq * fade);
        g_ring(BX + BW - 24.0f, BY + 28.0f, 22.0f + 30.0f * (1.0f - tq), 1.4f, 0.8f * tq * fade);
        break;
    case 7:                                                         /* RUNAWAY: a patch cable sways */
        for (i = 0; i < 9; i++) {
            f32 u = (f32)i * 0.125f;
            g_line(48.0f + 150.0f * u, 90.0f + 30.0f * sin_turns(u * 0.5f) + 3.0f * sin_turns(qt * 0.3f + u), 48.0f + 150.0f * (u + 0.125f),
                   90.0f + 30.0f * sin_turns((u + 0.125f) * 0.5f) + 3.0f * sin_turns(qt * 0.3f + u + 0.125f), 1.4f, 0.7f * fade);
        }
        break;
    default:                                                        /* HYVE, JUNO, BUCHLA: the real signal on the roof */
        if (vis->scope) {
            f32 pts[48];
            for (i = 0; i < 24; i++) {
                f32 sm = vis->scope[(vis->scope_pos + i * 16) % SCOPE_N];
                pts[2 * i] = 112.0f + 110.0f * (f32)i * (1.0f / 23.0f);
                pts[2 * i + 1] = 24.0f - 12.0f * clampf(sm * 3.0f, -1.0f, 1.0f);
            }
            g_poly(pts, 24, 0, 1.4f, 0.8f * fade);
        }
        break;
    }
    g_origin(0.0f, 0.0f);
    egg_run(vis);
}

const InstDef inst_frequency = {
    "TRANSMIT",
    {200, 255, 100},
    {"SHAPE", "MOTION", "PUSH", "RADIO"},
    {"STATIC", "MAYBE", "BREEZE", "CIRCLE", "SPOKES", "HUSH", "SKYLINE", "ESCAPE"},
    {{50, 50, 50, 30}, 0, {0, 60, 100, 50}, {0, 55, 0, 0}, {22, 5, 46, 55}, {0, 3, 1, 60}, {0, 0, 0}},
    0.475f,
    fq_block, fq_note, fq_render, 0, fq_draw,
};
