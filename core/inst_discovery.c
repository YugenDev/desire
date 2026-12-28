/* DISCOVERY: Daft Punk, one rebuilt sound and one scene per algorithm. Every reference is from the research notes
 * (dp.md); V = the artist or engineer said it, S = press or Wikipedia, W = weak (fan or analyst), U = unverified,
 * MINE = my own build where the sources give no settings. Pictures are generic shapes: no helmet, no likeness, no
 * logo, no cover art. There is one ink, a gold; "silver" is the bright steps of it (silver plus gold is the two-metal
 * palette of the 1999 helmets, S, WP-DP), so rows alternate between two ink levels (MINE).
 *
 *   K1 CUTOFF  the filter (x0.5 .. x2) of the algorithm, under a slow swept low-pass shared by all (MINE)
 *   K2 RESO    resonance: the filter's Q, a phaser's feedback or the pluck's ring, as each algorithm has it
 *   K3 PUMP    a gain duck on every note with a 170 ms release, up to -16 dB: the filter-house sidechain pump. A
 *              generic technique; it is U as a Daft Punk-documented one (MR-HW), so it is MINE as a colour.
 *   K4 VOCODE  how much of a two-formant vowel bank (Peterson-Barney vowel formants, MINE) is mixed in. Four
 *              algorithms have a floor of it: "every one of our vocal tracks uses a different vocoder" (Remix 2001 V)
 *
 * DAFUNK   Da Funk: a TB-303 (Bangalter bought one in 1993 and kept the best of random patterns, WP-DF S): a saw
 *          into a resonant 24 dB low-pass with a snappy envelope, an accent and distortion; the lead is a detuned
 *          pair a fourth apart, distorted (RM-HW W). Not an MS-20 (unsupported) and not an SH-101 (U). Accent odds MINE.
 * AROUND   Around the World: one bass sound, filter nearly closed, short decay (WP-ATW S, RM-HW); a square lead with
 *          resonance, and "a talk box": the vowel sweeps wow-wow (Bangalter, WP-ATW V; talk box on it is W, BJ). The
 *          dotted-eighth delay is the FX tuple's echo, not in the voice.
 * ONEMORE  One More Time: a hard-tuned vocoder-like voice: Auto-Tune used "in a way it wasn't designed to work"
 *          (WP-DIS V), so the pitch retunes at once to the nearest semitone; compressed and phased (the notes).
 *          Chord of root, minor third and fifth: MINE.
 * HARDER   Harder, Better, Faster, Stronger: a saw carrier through a vocoder (WP-HBFS S) with formants that step and a
 *          stuttered gate on a bouncy riff (Birdsong keyboard riff, WP-HBFS S). Gate pattern and octave bounce MINE.
 * DIGITAL  Digital Love: a Wurlitzer bridge and a guitar-like solo from sequencers (WP-DL S): a tine-like phase-
 *          modulated electric piano, and a mono lead with portamento and drive. Ratios MINE.
 * GIORGIO  Giorgio by Moroder: the modular was a custom Modcan, not a Moog, and the arpeggio was layered over several
 *          polysynths (WP-RAM S, SOS V): a 16th-note arp on three detuned saws, over a ladder bass (four poles);
 *          the arp pattern is MINE.
 * LUCKY    Get Lucky: Nile Rodgers' guitar "needed little processing", about a 5k EQ boost (SOS V); the bass is a bass
 *          guitar, not a synth (WP-GL S). Karplus-Strong's loop needs a delay line the voice cannot hold, so the string
 *          is its ringing modes, a noise pluck into two narrow band-passes, muted and high-passed, in 16ths with
 *          ghost notes; the bass is sine plus triangle with a short envelope (dp.md rebuild). The rhythm is MINE.
 * TRON     TRON: Legacy: an orchestra and electronics, "classic Hollywood scores ... clashed against electronics"
 *          (DT V): a slow-attack saw-stack string, a brass swell that opens its filter, a low pulse pulsing in
 *          eighths. Not a Moog or a Prophet (U). Settings MINE.
 *
 * Pictures (dp.md visual list): the Alive 2007 pyramid of LED panels (WP-A07 S) is a pyramid of stacked light bars:
 * one row per pitch-class band lights with the newest note, the rows below the level step up with it. The helmet
 * LEDs (WP-DP S) are a 5x7 dot-matrix strip that scrolls the algorithm name and the note. Scenes: TRON a perspective
 * grid with light streaks (the film S; the look MINE), LUCKY sparkle on a gold gradient (U), DAFUNK an original fox
 * silhouette with a boombox that pulses (the dog and boombox of the video, WP-DF S; the fox is MINE), AROUND stairs
 * with five figure groups, one per voice, not colour-coded (WP-ATW S), DIGITAL retro-anime star lines and a sunset
 * (Interstella 5555, WP-I55 S), GIORGIO a rack of patch cables (the modular, WP-RAM S), ONEMORE chrome bars and a pulsing
 * circle (Discovery chrome, U; MINE), HARDER a 12-band vocoder display (the vocoder, WP-HBFS S; the look MINE).
 * Big shapes stay still between notes; small parts step.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[8] = {0.68f, 0.63f, 2.6f, 1.0f, 0.96f, 0.75f, 1.8f, 1.1f};
static const f32 VOW[10] = {730.0f, 1090.0f, 530.0f, 1840.0f, 270.0f, 2290.0f, 570.0f, 840.0f, 300.0f, 870.0f};   /* a e i o u */
static const signed char ARP[8] = {0, 7, 12, 15, 19, 15, 12, 7};
#define ADV(p, inc) do { (p) += (inc); (p) -= (f32)(int)(p); } while (0)
#define DK(t) exp2fx(-1.4427f * isr / (t))

static void d_block(const Blk *b) { (void)b; }

static void d_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    if (!v->u[0]) v->u[0] = 0x5D1F7A03u + v->idx * 2767u;
    if (v->env < 0.001f) {
        for (i = 0; i < 14; i++) v->s[i] = 0.0f;
        for (i = 0; i < 4; i++) v->r[0].w[i] = v->r[1].w[i] = 0.0f;
        for (i = 0; i < 6; i++) v->ph[i] = i == 1 ? v->r1 : i == 2 ? v->r2 : 0.0f;
    }
    v->s[10] = 0.0f; v->s[11] = v->s[12] = v->s[13] = 1.0f;     /* time since the note, the pump, two envelopes */
}

static void d_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i, ri, rj, ns;
    f32 isr = b->isr, cm = exp2fx(2.0f * b->k[0] - 1.0f + 0.9f * tsin(b->time * 0.21f)), rz = b->k[1], pm = 0.85f * b->k[2], vc = b->k[3];
    f32 pitch = v->pitch + b->bend, d = minf(mtof(pitch) * isr, 0.3f), nrm = LEVEL[algo], sps = clampf(b->bpm, 40.0f, 240.0f) * (1.0f / 15.0f) * isr;
    f32 *s = v->s, *a = v->r[1].w, *ap = v->r[0].w;
    f32 ta = s[10], dk = s[11], e1 = s[12], e2 = s[13], ax = a[0], ay = a[1], az = a[2], aw = a[3];
    f32 pa = v->ph[0], pb = v->ph[1], pc = v->ph[2], pd = v->ph[3], pe = v->ph[4];
    f32 k1 = 0.999f, k2 = 0.999f, dd = DK(0.17f), vr, vw, fr, acc = 0.0f, dl = d * 1.3348f, ac = 0.0f, hk = 0.0f, gq = 1.0f, dq = d;
    Svf sa, sb, sc, sf, sg;

    svf_set(&sa, 1000.0f, 1.0f, isr); sb = sc = sa;
    vr = algo == 1 ? 4.0f * (0.5f + 0.5f * tsin(ta * 1.3f)) : algo == 2 ? (f32)(v->note % 5) : algo == 3 ? (f32)((((int)aw) * 3 + 1) % 5)
         : algo == 4 || algo == 7 ? 3.0f : algo == 5 ? 1.0f : 0.0f;                    /* the vowel row: a e i o u */
    ri = (int)vr; fr = vr - (f32)ri; rj = ri < 4 ? ri + 1 : 4;
    vw = vc + (algo == 1 ? 0.25f : algo == 2 ? 0.4f : algo == 3 ? 0.5f : 0.0f) * (1.0f - vc);
    svf_set(&sf, lerpf(VOW[2 * ri], VOW[2 * rj], fr), 5.0f, isr);
    svf_set(&sg, lerpf(VOW[2 * ri + 1], VOW[2 * rj + 1], fr), 5.0f, isr);

    switch (algo) {
    case 0:                                      /* DAFUNK */
        acc = v->r1 > 0.6f ? 1.0f : 0.0f; k2 = DK(0.17f);
        svf_set(&sa, 200.0f * cm * (1.0f + (5.0f + 4.0f * acc) * e2), 0.9f + 3.5f * rz, isr); sb = sa;
        svf_set(&sc, 2600.0f * cm, 0.8f, isr);
        break;
    case 1:                                      /* AROUND */
        k1 = DK(0.45f); k2 = DK(0.25f);
        svf_set(&sa, 150.0f * cm * (1.0f + 1.6f * e2), 1.0f + 4.0f * rz, isr);
        svf_set(&sb, 2000.0f * cm, 1.5f + 5.0f * rz, isr);
        break;
    case 2:                                      /* ONEMORE */
        dq = minf(mtof((f32)ifloor(pitch + 0.5f)) * isr, 0.3f);
        ac = tanfx(H1_PI * 320.0f * exp2fx(3.0f * (0.5f + 0.5f * tsin(b->time * 0.3f))) * isr); ac = (ac - 1.0f) / (ac + 1.0f);
        svf_set(&sa, 3200.0f * cm, 0.7f + 2.5f * rz, isr);
        break;
    case 3:                                      /* HARDER */
        k1 = DK(0.18f);
        svf_set(&sa, 3500.0f * cm, 0.7f + 2.5f * rz, isr);
        break;
    case 4:                                      /* DIGITAL */
        k1 = DK(0.45f); k2 = DK(1.4f);
        if (ta == 0.0f) ax = pitch - 3.0f;
        ax += (pitch - ax) * (1.0f - exp2fx(-(f32)n * isr * 16.0f * 1.4427f));
        dq = minf(mtof(ax + 0.15f * sat((ta - 0.5f) * 2.0f) * tsin(ta * 5.5f)) * isr, 0.25f);
        svf_set(&sa, 1900.0f * cm, 0.9f + 4.0f * rz, isr);
        break;
    case 5:                                      /* GIORGIO */
        k1 = DK(0.7f); k2 = DK(0.09f);
        if (ay == 0.0f) ay = 1.0f;
        svf_set(&sa, 1300.0f * cm * (0.5f + 2.5f * e2), 1.0f + 3.5f * rz, isr);
        svf_set(&sb, 240.0f * cm * (1.0f + 3.0f * e1), 0.9f + 3.0f * rz, isr); sc = sb;
        break;
    case 6:                                      /* LUCKY */
        k1 = DK(0.075f); k2 = DK(0.4f);
        gq = 20.0f + 70.0f * rz;
        svf_set(&sa, mtof(pitch), gq, isr); svf_set(&sb, 2.01f * mtof(pitch), 0.75f * gq, isr);
        gq = 30.0f * sqrtfx(gq * (1.0f / 50.0f));
        hk = clampf(6.283f * 600.0f * cm * isr, 0.0005f, 0.6f);
        break;
    default:                                     /* TRON */
        e1 = sat(ta * 0.7f); e2 = sat((ta - 0.35f) * 0.8f);
        svf_set(&sa, 450.0f * cm * (1.0f + 4.0f * e1 * e1), 0.8f + 1.5f * rz, isr);
        svf_set(&sb, 800.0f * cm * (1.0f + 3.0f * e2), 1.0f + 3.0f * rz, isr);
        svf_set(&sc, 300.0f * cm, 0.9f + 2.5f * rz, isr);
        break;
    }

    for (i = 0; i < n; i++) {
        f32 nz = noise_s(&v->u[0]), y = 0.0f, x, z, lo, bp, lo2, bp2;
        int k;
        ta += isr;
        switch (algo) {
        case 0:                                  /* a 303: saw, 24 dB resonant low-pass, accent, distortion; a lead a fourth up */
            SVF_TICK(sa, &s[0], saw_bl(pa, d * 0.5f), lo, bp);
            SVF_TICK(sb, &s[2], lo, lo2, bp2);
            x = softclip(lo2 * (2.5f + 2.0f * acc));
            SVF_TICK(sc, &s[4], softclip((saw_bl(pc, dl) + saw_bl(pd, dl * 1.007f)) * 4.0f), lo, bp);
            y = x * 0.9f + lo * 0.3f;
            ADV(pa, d * 0.5f); ADV(pc, dl); ADV(pd, dl * 1.007f);
            e2 *= k2;
            break;
        case 1:                                  /* the one bass, filter nearly closed; a resonant square lead */
            SVF_TICK(sa, &s[0], saw_bl(pa, d * 0.5f), lo, bp);
            SVF_TICK(sb, &s[2], pulse_bl(pc, d, 0.5f), lo2, bp2);
            y = lo * 1.8f * (0.3f + 0.7f * e1) + lo2 * 0.5f;
            ADV(pa, d * 0.5f); ADV(pc, d);
            e1 *= k1; e2 *= k2;
            break;
        case 2:                                  /* three hard-tuned saws, a compressor, a four-stage phaser */
            SVF_TICK(sa, &s[0], saw_bl(pa, dq) + 0.8f * saw_bl(pb, dq * 1.1892f) + 0.8f * saw_bl(pc, dq * 1.5025f), lo, bp);
            ay += (absf(lo) - ay) * (absf(lo) > ay ? 0.02f : 0.0008f);
            x = softclip(lo / (0.25f + 1.5f * ay));
            z = x + (0.3f + 0.5f * rz) * az;
            for (k = 0; k < 4; k++) { f32 w = ac * z + ap[k]; ap[k] = z - ac * w; z = w; }
            az = z;
            y = 0.5f * (x + z);
            ADV(pa, dq); ADV(pb, dq * 1.1892f); ADV(pc, dq * 1.5025f);
            break;
        case 3:                                  /* a vocoded riff: a saw pair, a stuttered gate, an octave bounce */
            aw += sps; if (aw >= 16.0f) aw -= 16.0f;
            ns = (int)aw;
            if (ns != (int)az) { az = (f32)ns; e1 = 1.0f; }
            ap[0] += ((f32)((0xB6DBu >> ns) & 1u) - ap[0]) * 0.004f;
            x = d * ((ns & 3) == 3 ? 2.0f : 1.0f);
            SVF_TICK(sa, &s[0], saw_bl(pa, x) + 0.7f * saw_bl(pb, x * 1.006f), lo, bp);
            y = lo * ap[0] * (0.5f + 0.5f * e1);
            ADV(pa, x); ADV(pb, x * 1.006f);
            e1 *= k1;
            break;
        case 4:                                  /* a tine electric piano, and a portamento lead with drive */
            x = tsin(pa + (0.5f + 1.5f * e1) * tsin(pa)) * e2;
            SVF_TICK(sa, &s[0], softclip((saw_bl(pc, dq) + 0.6f * pulse_bl(pd, dq, 0.4f)) * 3.0f), lo, bp);
            y = x * 0.7f + lo * 0.5f * sat((ta - 0.08f) * 8.0f);
            ADV(pa, d); ADV(pc, dq); ADV(pd, dq);
            e1 *= k1; e2 *= k2;
            break;
        case 5:                                  /* a 16th arp on three detuned saws over a ladder bass */
            aw += sps; if (aw >= 16.0f) aw -= 16.0f;
            ns = (int)aw;
            if (ns != (int)az) { az = (f32)ns; e2 = 1.0f; ay = exp2fx((f32)ARP[ns & 7] * (1.0f / 12.0f)); }
            x = minf(d * ay, 0.3f);
            SVF_TICK(sa, &s[0], (saw_bl(pa, x) + saw_bl(pb, x * 1.005f) + saw_bl(pc, x * 0.995f)) * 0.4f, lo, bp);
            SVF_TICK(sb, &s[2], saw_bl(pd, d * 0.25f), lo2, bp2);
            SVF_TICK(sc, &s[4], lo2, z, bp2);
            y = lo * (0.25f + 0.75f * e2) * 0.9f + z * 1.2f;
            ADV(pa, x); ADV(pb, x * 1.005f); ADV(pc, x * 0.995f); ADV(pd, d * 0.25f);
            e2 *= k2;
            break;
        case 6:                                  /* a muted scratch in 16ths, ghost notes between; a bass guitar under it */
            aw += sps; if (aw >= 16.0f) aw -= 16.0f;
            ns = (int)aw;
            if (ns != (int)az) { az = (f32)ns; e1 = ((0xB6B6u >> ns) & 1u) ? ((ns & 3) == 0 ? 1.0f : 0.75f) : 0.2f; }
            x = nz * e1;
            ax += (x - ax) * hk;
            SVF_TICK(sa, &s[0], x, lo, bp);
            SVF_TICK(sb, &s[2], x, lo2, bp2);
            y = (bp * sa.k + 0.6f * bp2 * sb.k) * gq + 0.35f * (x - ax);
            x = 4.0f * absf(pc - 0.5f) - 1.0f;
            y += (0.7f * tsin(pc) + 0.3f * x) * e2 * 0.7f;
            ADV(pc, d * 0.25f);
            e1 *= k1; e2 *= k2;
            break;
        default:                                 /* a bowed string stack, a brass swell, a pulse under them */
            ADV(aw, sps * 0.5f);
            SVF_TICK(sa, &s[0], (saw_bl(pa, d * 0.997f) + saw_bl(pb, d) + saw_bl(pc, d * 1.004f)) * 0.33f + nz * 0.02f, lo, bp);
            SVF_TICK(sb, &s[2], saw_bl(pd, d), lo2, bp2);
            SVF_TICK(sc, &s[4], pulse_bl(pe, d * 0.25f, 0.35f), z, bp2);
            y = lo * e1 * 0.9f + lo2 * e2 * 0.5f + z * (0.4f + 0.6f * tsin(aw)) * 0.8f;
            ADV(pa, d * 0.997f); ADV(pb, d); ADV(pc, d * 1.004f); ADV(pd, d); ADV(pe, d * 0.25f);
            break;
        }
        SVF_TICK(sf, &s[6], y, lo, bp);          /* VOCODE: two formants */
        SVF_TICK(sg, &s[8], y, lo2, bp2);
        y += vw * (1.6f * (bp * sf.k + 0.7f * bp2 * sg.k) - 0.65f * y);
        dk *= dd;                                /* PUMP */
        out[i] = softclip(y * (1.0f - pm * dk)) * nrm;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pc; v->ph[3] = pd; v->ph[4] = pe;
    s[10] = ta; s[11] = dk; s[12] = e1; s[13] = e2; a[0] = ax; a[1] = ay; a[2] = az; a[3] = aw;
}

/* ---- picture: the pyramid of light bars and the dot-matrix strip are in every algorithm; one scene behind them ---- */
static const uint8_t FONT[37][5] = {             /* the 5x7 dot-matrix font: A-Z, 0-9, '#'; bit 0 is the top row */
    {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22}, {0x7F, 0x41, 0x41, 0x22, 0x1C},
    {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7F, 0x08, 0x08, 0x08, 0x7F},
    {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
    {0x7F, 0x02, 0x0C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 0x09, 0x09, 0x09, 0x06},
    {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7F, 0x01, 0x01},
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 0x08, 0x14, 0x63},
    {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43},
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31},
    {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03},
    {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1E}, {0x14, 0x7F, 0x14, 0x7F, 0x14}};
static const uint8_t CAB[4][4] = {{0, 1, 1, 4}, {0, 5, 2, 2}, {1, 0, 2, 6}, {0, 7, 2, 4}};   /* a patch cable: row, column to row, column */
static f32 lev_s, hop, hop_t;
static uint32_t seen_n;
static char msg[40];
static int msg_len, msg_key = -1;

static SMALL void pyramid(int lit, f32 lev)      /* seven bars, silver and gold in turn; the newest note's bar flares */
{
    int j, up = (int)(lev * 8.0f);
    for (j = 0; j < 7; j++) {
        f32 y = 30.0f + (f32)j * 13.0f, w0 = 4.0f + (y - 30.0f) * 0.9f, w1 = w0 + 8.1f, al = (j & 1) ? 0.72f : 0.8f, p[8];
        if (6 - j < up) al = 0.9f;
        if (j == lit) al = hop > 0.4f ? 1.0f : 0.9f;
        p[0] = 120.0f - w0; p[1] = y; p[2] = 120.0f + w0; p[3] = y; p[4] = 120.0f + w1; p[5] = y + 9.0f; p[6] = 120.0f - w1; p[7] = y + 9.0f;
        g_fill(p, 4, al);
    }
}

static SMALL void led(f32 t, int algo, int pc, int heard, int oct)   /* a 5x7 dot strip, 36 columns, scrolling 7 a second */
{
    static const char NN[] = "C C#D D#E F F#G G#A A#B ";
    int c, r, key = algo * 1000 + (heard ? 1 + pc + 12 * oct : 0), sc = (int)(t * 7.0f);
    if (key != msg_key) {
        const char *nm = algo == 2 ? "ONE MORE TIME" : inst_discovery.algo[algo];
        int n = 0;
        msg_key = key;
        while (*nm && n < 16) msg[n++] = *nm++;
        msg[n++] = ' '; msg[n++] = ' ';
        if (heard) {
            msg[n++] = NN[2 * pc];
            if (NN[2 * pc + 1] != ' ') msg[n++] = NN[2 * pc + 1];
            msg[n++] = (char)('0' + oct);
            msg[n++] = ' '; msg[n++] = ' ';
        }
        msg_len = n;
    }
    for (c = 0; c < 36; c++) {
        int col = (sc + c) % (msg_len * 6), ch = msg[col / 6], gi = ch >= 'A' && ch <= 'Z' ? ch - 'A' : ch >= '0' && ch <= '9' ? ch - '0' + 26 : ch == '#' ? 36 : -1;
        unsigned bits = gi < 0 || col % 6 > 4 ? 0u : FONT[gi][col % 6];
        for (r = 0; r < 7; r++) g_rect(48.0f + (f32)(c * 4), 186.0f + (f32)(r * 4), 3.0f, 3.0f, (bits >> r) & 1u ? 0.95f : 0.18f);
    }
}

static APART void sc_dafunk(void)                /* a sitting fox and a boombox whose speakers pulse */
{
    f32 r = 5.0f + 4.0f * hop;
    g_ellipse(88.0f, 166.0f, 20.0f, 13.0f, 0.0f, 0.75f); g_disc(116.0f, 150.0f, 10.0f, 0.78f);
    g_fill((const f32[]){125.0f, 147.0f, 141.0f, 153.0f, 125.0f, 156.0f}, 3, 0.78f);
    g_fill((const f32[]){109.0f, 143.0f, 112.0f, 127.0f, 119.0f, 141.0f}, 3, 0.78f);
    g_fill((const f32[]){116.0f, 141.0f, 124.0f, 128.0f, 126.0f, 144.0f}, 3, 0.78f);
    g_poly((const f32[]){72.0f, 170.0f, 58.0f, 164.0f, 52.0f, 150.0f, 56.0f, 140.0f}, 4, 0, 6.0f, 0.75f);
    g_rect(76.0f, 170.0f, 5.0f, 12.0f, 0.75f); g_rect(100.0f, 170.0f, 5.0f, 12.0f, 0.75f);
    g_rect(150.0f, 154.0f, 44.0f, 26.0f, 0.4f); g_rect(150.0f, 154.0f, 44.0f, 2.0f, 0.85f); g_line(160.0f, 154.0f, 164.0f, 146.0f, 2.0f, 0.8f);
    g_ring(162.0f, 168.0f, r, 1.6f, 0.95f); g_ring(182.0f, 168.0f, r, 1.6f, 0.95f);
}

static APART void sc_around(f32 t, f32 lev)      /* stairs, five figure groups bobbing with the beat */
{
    int k;
    for (k = 0; k < 5; k++) {
        f32 x = 38.0f + (f32)k * 34.0f, y = 172.0f - (f32)k * 9.0f, b = lev > 0.1f ? (f32)(((int)(t * 4.0f) + k) & 1) * 3.0f : 0.0f, h = y - b;
        g_rect(x - 14.0f, y, 34.0f, 182.0f - y, 0.4f); g_rect(x - 14.0f, y, 34.0f, 2.0f, 0.85f);
        if (k == 0) g_rect(x - 3.0f, h - 17.0f, 6.0f, 6.0f, 0.9f);                       /* robots: a boxed head */
        else if (k == 2) { g_rect(x - 8.0f, h - 5.0f, 16.0f, 3.0f, 0.9f); g_disc(x + 10.0f, h - 4.0f, 3.0f, 0.9f); continue; }   /* swimmers lie */
        else g_disc(x, h - 14.0f, 3.2f, 0.9f);
        g_rect(x - 2.0f, h - 11.0f, 4.0f, 8.0f, 0.9f);
        if (k == 1) g_line(x - 2.0f, h - 3.0f, x - 4.0f, h, 1.4f, 0.9f);                  /* tracksuit athletes: striding legs */
        if (k == 3) g_ring(x, h - 14.0f, 4.5f, 1.2f, 0.9f);                              /* skeletons: a ribbed look */
        if (k == 4) { g_line(x - 4.0f, h - 9.0f, x + 4.0f, h - 9.0f, 1.2f, 0.4f); g_line(x - 4.0f, h - 5.0f, x + 4.0f, h - 5.0f, 1.2f, 0.4f); }
    }
}

static APART void sc_digital(f32 t)              /* a sun on the horizon with stripes, star lines going out sideways */
{
    int i;
    g_disc(120.0f, 158.0f, 30.0f, 0.8f);
    g_mode(G_PAINT);
    for (i = 0; i < 5; i++) g_rect(86.0f, 160.0f + (f32)i * 4.0f, 68.0f, 1.0f + (f32)i * 0.7f, 0.0f);
    g_mode(G_MAX);
    g_line(30.0f, 158.0f, 210.0f, 158.0f, 1.6f, 0.8f);
    for (i = 0; i < 12; i++) {
        f32 an = (i < 6 ? 0.5f + 0.03f * (f32)i : 0.82f + 0.03f * (f32)(i - 6)), r0 = 44.0f, r1 = 56.0f + (f32)(((int)(t * 4.0f) + i) % 3) * 10.0f;
        g_line(120.0f + r0 * cos_turns(an), 158.0f + r0 * sin_turns(an), 120.0f + r1 * cos_turns(an), 158.0f + r1 * sin_turns(an), 1.4f, 0.8f);
    }
}

static APART void sc_giorgio(void)               /* a modular rack: three panels of jacks and patch cables that sag on a note */
{
    int i, j;
    for (i = 0; i < 3; i++) {
        g_rect(46.0f, 130.0f + (f32)i * 17.0f, 148.0f, 14.0f, 0.3f); g_rect(46.0f, 130.0f + (f32)i * 17.0f, 148.0f, 1.5f, 0.8f);
        for (j = 0; j < 8; j++) g_disc(60.0f + (f32)j * 17.0f, 138.0f + (f32)i * 17.0f, 2.4f + (i == 1 && j == 4 ? 1.5f * hop : 0.0f), 0.95f);
    }
    for (i = 0; i < 4; i++) {
        f32 x0 = 60.0f + (f32)CAB[i][1] * 17.0f, y0 = 138.0f + (f32)CAB[i][0] * 17.0f, x1 = 60.0f + (f32)CAB[i][3] * 17.0f, y1 = 138.0f + (f32)CAB[i][2] * 17.0f;
        f32 sag = 10.0f + 6.0f * hop, p[8] = {x0, y0, 0, 0, 0, 0, x1, y1};
        p[2] = x0 + (x1 - x0) * 0.2f; p[3] = y0 + sag; p[4] = x0 + (x1 - x0) * 0.8f; p[5] = y1 + sag;
        g_poly(p, 4, 0, 2.2f, 0.75f);
    }
}

static APART void sc_lucky(f32 t)                /* a gold gradient and sparkle that twinkles in steps */
{
    int i;
    g_fillv((const f32[]){36.0f, 130.0f, 204.0f, 130.0f, 204.0f, 182.0f, 36.0f, 182.0f}, 4, 130.0f, 0.1f, 182.0f, 0.5f);
    for (i = 0; i < 8; i++) {
        f32 x = 48.0f + (f32)((i * 53) % 144), y = 134.0f + (f32)((i * 29) % 44), r = (((int)(t * 5.0f) + i * 3) & 3) == 0 ? 6.0f : 2.5f;
        g_line(x - r, y, x + r, y, 1.3f, 0.95f); g_line(x, y - r, x, y + r, 1.3f, 0.95f);
    }
}

static APART void sc_tron(f32 t)                 /* a perspective grid, two light streaks running down the lanes */
{
    int i;
    f32 sc = (f32)(int)(t * 3.0f) * (1.0f / 15.0f);
    for (i = -3; i <= 3; i++) g_line(120.0f, 128.0f, 120.0f + (f32)i * 30.0f, 182.0f, 1.2f, 0.55f);
    for (i = 0; i < 5; i++) {
        f32 u = (f32)i * 0.2f + fractf(sc) * 0.2f;
        g_line(40.0f, 128.0f + 54.0f * u * u, 200.0f, 128.0f + 54.0f * u * u, 1.2f, 0.55f);
    }
    for (i = 0; i < 2; i++) {
        f32 u = fractf((f32)(int)(t * 4.0f) * 0.07f + (f32)i * 0.5f), x = 120.0f + (f32)(2 * i - 1) * 30.0f * 2.0f * u, y = 128.0f + 54.0f * u;
        g_line(x - (f32)(2 * i - 1) * 8.0f * u, y - 8.0f * u, x, y, 2.4f, 0.95f);
    }
}

static APART void sc_chrome(f32 t)               /* chrome bars either side of the pyramid, a pulse circle under it */
{
    int i;
    for (i = 0; i < 4; i++) {
        f32 h = 14.0f + (f32)((((int)(t * 3.0f) + i * 2) % 4) * 6);
        g_rect(30.0f + (f32)i * 9.0f, 182.0f - h, 6.0f, h, 0.72f); g_rect(204.0f - (f32)i * 9.0f, 182.0f - h, 6.0f, h, 0.72f);
    }
    g_ring(120.0f, 156.0f, 16.0f + 14.0f * hop, 2.2f, 0.85f); g_ring(120.0f, 156.0f, 8.0f, 1.6f, 0.75f);
}

static APART void sc_bands(f32 t)                /* a 12-band vocoder display: bars that step eight times a second */
{
    int i, q = (int)(t * 8.0f);
    for (i = 0; i < 12; i++) {
        f32 h = (f32)(8 + (q * 7 + i * 13 + (i * i) % 5) % 6 * 7);
        g_rect(48.0f + (f32)i * 12.5f, 182.0f - h, 8.0f, h, 0.74f);
    }
}

/* the battery: a meter of gold steps at the left edge, the pyramid's two metals, lit from the bottom. On USB power
 * a step climbs it; on a low battery the lit ones blink */
static APART void meter(const Vis *vis)
{
    f32 n = 6.0f * sat(vis->batt), k = batt_blink(vis);
    int i, run = (int)(vis->t * 6.0f) % 6;
    if (vis->batt < 0.0f) return;
    for (i = 0; i < 6; i++) {
        f32 y = 110.0f - 11.0f * (f32)i, w = 8.0f + 1.6f * (f32)i, lit = sat(n - (f32)i), a;
        if (!i) lit = maxf(lit, 0.6f);                    /* (one is left to blink when empty) */
        a = 0.18f + (((i & 1) ? 0.72f : 0.8f) - 0.18f) * sat(lit * 1.5f) * k;
        if (vis->batt_usb) a = i == run ? 1.0f : a * 0.75f;
        g_rect(8.0f, y, w, 7.0f, a);
    }
}

static SMALL void d_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, pc = (int)maxf(vis->last_pitch, 0.0f), oct = imin(pc / 12 - 1, 9);
    f32 t = vis->t, dt = vis->dt, fade = 0.3f + 0.7f * (f32)(int)(absf(2.0f * vis->algo_t - 1.0f) * 3.0f) * (1.0f / 3.0f), lev;

    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = (f32)(int)(sat(lev_s * 2.0f) * 4.0f) * 0.25f;
    if (vis->notes != seen_n) { seen_n = vis->notes; hop_t = 1.0f; }
    hop_t = maxf(0.0f, hop_t - dt * 2.5f);
    hop = (f32)(int)(hop_t * 4.0f + 0.99f) * 0.25f;
    pc %= 12;

    g_dim(fade);
    switch (algo) {
    case 0: sc_dafunk(); break;
    case 1: sc_around(t, lev); break;
    case 2: sc_chrome(t); break;
    case 3: sc_bands(t); break;
    case 4: sc_digital(t); break;
    case 5: sc_giorgio(); break;
    case 6: sc_lucky(t); break;
    default: sc_tron(t); break;
    }
    pyramid(pc * 7 / 12, lev);
    led(t, algo, pc, vis->notes != 0u, imax(oct, 0));
    g_dim(1.0f);
    meter(vis);
}

const InstDef inst_discovery = {
    "CHROME",
    {255, 205, 110},
    {"CUTOFF", "RESO", "PUMP", "VOCODE"},
    {"GROOVE", "ROTATE", "ENCORE", "FORGE", "BINARY", "CLICK", "FORTUNE", "GRID"},
    {{45, 50, 55, 45}, 0, {2, 55, 100, 46}, {0, 55, 0, 0}, {10, 4, 34, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.3f,
    d_block, d_note, d_render, 0, d_draw,
};
