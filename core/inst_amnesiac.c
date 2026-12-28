/* AMNESIAC: Radiohead, one rebuilt sound and one scene per algorithm. Every reference is from the research notes
 * (rh.md). Confidence: V = the band or its engineer said it, S = press or Wikipedia, W = weak (a search snippet),
 * U = unverified and NOT used, MINE = my own build where the sources give no settings. Sources: BBC = Jonny and Colin
 * on BBC Radio 3, 2001 (V); WP-x = the Wikipedia page of the album or song x; FM = Factmag, "OK Computer gear" 2017 (S);
 * C74 = Cycling '74 interview with Jonny Greenwood (V). Pictures are generic shapes: no logo, no cover art, no
 * likeness, no figure. One ink, a bleached bone (OK Computer: "the colour of bleached bone", WP-OKC S; the exact hue
 * is MINE, picked because no other instrument uses it).
 *
 *   K1 CUTOFF  the filter of the algorithm (x0.25 .. x4): the pulse filter, the strings, the noise gate, the mutator
 *   K2 WOBBLE  tape wow and flutter on the pitch: a Roland Space Echo on "Subterranean Homesick Alien" (FM S); one
 *              tape for every voice, the depths are MINE
 *   K3 DRIFT   what wanders in the algorithm: a detune, a filter, a tempo, a cluster, a phase (as each has it)
 *   K4 SPACE   a four-stage dispersive feedback chain (a small spring-like "boing"), MINE; Jonny's Martenot is heard
 *              with spring reverb (BBC V), so DISAPPR never has it fully off
 *
 * EVERYTH  "Everything in Its Right Place": moved from piano to a Prophet-5 (WP-EIRP S): two detuned pulse oscillators
 *          into a four-pole low-pass, slow filter drift. The Wurlitzer, Rhodes and 437 Hz claims are U, not used.
 *          Detune, pulse widths and drift depth MINE.
 * DISAPPR  "How to Disappear Completely": the strings were first written with an Ondes Martenot multitracked (BBC V):
 *          two sines and two filtered saws, a ribbon-like glide up into each note, vibrato, a slow attack, layers that
 *          drift apart (DRIFT). The palme speaker (WP-AMN S, on another song) is stood in for by the spring chain.
 * IDIOTEQ  "Idioteque": Jonny built a drum machine from old modules, white noise gated by a second circuit (BBC V), and
 *          a four-chord synth phrase from Paul Lansky's "Mild und leise" (WP-IDI S). Pitch class picks the part (MINE):
 *          C to E the noise drums (kick, snare, hat as a filter gated in a 16-step pattern), F to B the looped four-
 *          chord FM organ. The patterns, the chords and the FM ratios are MINE. DRIFT wanders the tempo.
 * KARMA    "Karma Police": the ending is a delay pushed into self-oscillation with its time slowly lowered (WP-KP S;
 *          AMS DMX 15-80S, Factmag S). The voice holds no long delay line, so the squeal is an oscillator that grows
 *          soft-clipped after half a second, its pitch rising as the "delay time" shortens: MINE. The piano is its
 *          modes (a hammer thump and three decaying partials), MINE.
 * PARANOI  "Paranoid Android": the solo through a Mutronics Mutator, synth-like sweeps (WP-PA S, FM S); 7/8 bars (WP-PA S).
 *          A distorted saw pair into an envelope-followed resonant filter, riffing in seven eighths (3+2+2, MINE).
 *          The RAT pedal and the Kaoss Pad here are U, not used.
 * CLIMBNG  "Climbing Up the Walls": 16 strings, Penderecki's Threnody (V Jonny, WP-CUW S): five saws in a semitone
 *          cluster, a slow swell, a random pitch walk. The width and walk are MINE (quarter tones are not in the text).
 * RECKONR  "Reckoner": "frosty, clanging" percussion (WP-IR S) as an FM bell, over two arpeggios of one loop at slightly
 *          different speeds that drift in phase (the Steve Reich phasing of "Weird Fishes", WP-IR S). Ratios MINE.
 * BLOOM    "Bloom": a piano loop, horns, complex rhythms; the album assembled by looping the band's own playing
 *          (WP-TKOL V/S): three loops of five, seven and nine eighths, two piano voices and a horn, whose speeds drift.
 *
 * Pictures (rh.md visual list): the Kid A range (angular white peaks, Artex grain, one saturated band, WP-KA S;
 * the red sky is U, so the band is only the ink at full) is in every algorithm and stays still between notes
 * (the grain re-rolls on a note, MINE). EVERYTH one word of pixel text flickering to the pulse (U as a source,
 * MINE); DISAPPR drifting grey smudges (weather on canvases, WP-AMSP S; the grey is U); IDIOTEQ a line maze with a
 * moving dot (the Amnesiac minotaur and library-book case, WP-AMN S); KARMA white line doodles and mutating motorway
 * arrows (WP-OKC S); PARANOI vertical strands of dots, brightness by voice (the 2008 LED forest, WP-IR S);
 * CLIMBNG a dot cloud as a rotating blob, density by loudness ("House of Cards" lidar, WP-IR S); RECKONR saturated
 * blobs bleeding downward (wax, WP-IR S; the drips are U); BLOOM fog-layered trees (Donwood, WP-TKOL V/S).
 * Big shapes stay still between notes; motion steps 6 to 12 times a second.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[NALGO] = {0.54f, 1.13f, 2.0f, 0.8f, 0.5f, 1.74f, 1.55f, 0.9f, 0.0f};
static const signed char ARP[8] = {0, 3, 7, 10, 12, 10, 7, 3}, SCL[5] = {0, 3, 7, 10, 12}, CHD[4] = {0, 5, 3, 7};
static const f32 DFC[3] = {120.0f, 1900.0f, 7500.0f}, DQ[3] = {2.0f, 1.1f, 0.8f}, CLU[5] = {0.0f, 0.5f, -0.5f, 1.0f, -1.0f};
#define ADV(p, inc) do { (p) += (inc); (p) -= (f32)(int)(p); } while (0)
#define DK(t) exp2fx(-1.4427f * isr / (t))
#define BK(t) exp2fx(-1.4427f * bs / (t))
#define STEP(p, len) iclamp((int)((p) * (f32)(len)), 0, (len) - 1)

static f32 tw, tf, td;                           /* the tape's wow and flutter and a slow drift, in turns: one tape for all voices */

static void a_block(const Blk *b)
{
    tw += b->step * 0.8f; tw -= (f32)(int)tw; tf += b->step * 7.3f; tf -= (f32)(int)tf; td += b->step * 0.09f; td -= (f32)(int)td;
}

static void a_note(Voice *v, const Blk *b)
{
    f32 *a = v->r[1].w;
    int i;
    if (!v->u[0]) v->u[0] = 0x52414401u + v->idx * 2713u;
    if (v->env < 0.001f) {
        for (i = 0; i < 14; i++) v->s[i] = 0.0f;
        for (i = 0; i < 4; i++) v->r[0].w[i] = a[i] = 0.0f;
        for (i = 0; i < 6; i++) v->ph[i] = i == 1 ? v->r1 : i == 2 ? v->r2 : 0.0f;
    }
    v->q[0] = v->q[1] = v->q[2] = 99u; v->q[3] = v->u[1] = v->u[2] = 0u;
    if (b->algo != 5) a[0] = a[1] = 1.0f;
    switch (b->algo) {
    case 1: a[0] = 0.0f; break;                                  /* attack, glide */
    case 2: a[0] = 0.0f; v->u[1] = (v->note % 12) < 5 ? 0u : 1u; a[2] = 1.0f; v->ph[3] = 0.0f; break;
    case 3: a[1] = 0.004f; a[2] = a[3] = 1.0f; break;            /* piano, squeal, delay time, hammer */
    case 4: a[1] = 0.0f; v->ph[3] = 0.0f; break;
    case 5: v->ph[5] = 0.25f; break;                             /* swell */
    case 6: a[1] = a[2] = 0.0f; v->ph[4] = v->ph[5] = 0.0f; break;
    case 7: a[0] = a[1] = a[2] = 0.0f; v->ph[3] = v->ph[4] = v->ph[5] = 0.0f; break;
    default: break;
    }
}

static void a_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i, k, sn;
    f32 isr = b->isr, bs = (f32)n * isr, cm = exp2fx(4.0f * b->k[0] - 2.0f), wob = b->k[1], dr = b->k[2], sp = b->k[3];
    f32 pitch = v->pitch + b->bend + wob * (0.45f * tsin(tw) + 0.12f * tsin(tf)), d, nrm = LEVEL[algo] * (algo == 2 && (v->note % 12) < 5 ? 1.3f : 1.0f), tt = v->age;   /* (IDIOTEQ's drums were 3 dB under its chords) */
    f32 sps = clampf(b->bpm, 40.0f, 240.0f) * (1.0f / 15.0f) * isr, sb16 = sps * (f32)n, fb = 0.45f + 0.35f * sp;
    f32 *s = v->s, *ap = v->r[0].w, *a = v->r[1].w;
    f32 p0 = v->ph[0], p1 = v->ph[1], p2 = v->ph[2], p3 = v->ph[3], p4 = v->ph[4], p5 = v->ph[5];
    f32 e1 = a[0], e2 = a[1], e3 = a[2], e4 = a[3], k1 = 0.999f, k2 = 0.999f, w0 = 0.0f, w1 = 0.0f, w2 = 0.0f, w3 = 0.0f, w4 = 0.0f;
    f32 ci[4] = {0.0f, 0.0f, 0.0f, 0.0f}, bcap = 3.0f;
    Svf sa, sb;

    if (algo == 1) { sp = 0.2f + 0.8f * sp; fb = 0.8f; }         /* the palme-like ring */
    svf_set(&sa, 1000.0f, 1.0f, isr); sb = sa;
    d = minf(mtof(pitch) * isr, 0.3f);
    switch (algo) {
    case 0:
        w0 = 1.0015f + 0.012f * dr; w1 = 0.5f + 0.28f * tsin(td + v->r2); w2 = 0.5f - 0.28f * tsin(td + v->r2 + 0.37f);
        svf_set(&sa, 380.0f * cm * (1.0f + 3.0f * e1) * exp2fx((0.3f + 1.4f * dr) * tsin(td + v->r1)), 1.6f, isr); sb = sa;
        e1 *= BK(0.9f);
        break;
    case 1:
        pitch += 0.22f * sat(tt * 0.8f) * tsin(p4) - 2.5f * e2; d = minf(mtof(pitch) * isr, 0.3f);
        p4 += bs * 5.4f; p4 -= (f32)(int)p4; e2 *= BK(0.2f);
        w0 = 0.0008f + 0.012f * dr;
        w1 = d * (1.0f - w0 * (1.0f + 0.5f * tsin(td + v->r1))); w2 = d * (1.0f + w0 * (1.0f + 0.5f * tsin(td + v->r2)));
        w3 = d * (1.0f + 1.7f * w0); w4 = d * (1.0f - 2.3f * w0);
        svf_set(&sa, 1100.0f * cm, 0.9f, isr);
        k1 = 1.0f - DK(0.45f);
        break;
    case 2:
        w0 = 1.0f + 0.3f * dr * (0.5f + 0.5f * tsin(td));
        p3 += sb16 * w0 * (1.0f / 16.0f); p3 -= (f32)(int)p3;
        sn = STEP(p3, 16);
        if ((uint32_t)sn != v->q[0]) {
            v->q[0] = (uint32_t)sn;
            if (v->u[1] == 0u) {
                int t = (0x0921u >> sn) & 1u ? 0 : (0x1010u >> sn) & 1u ? 1 : (0xAAAAu >> sn) & 1u ? 2 : -1;
                if (t >= 0) { e1 = 1.0f; v->u[2] = (uint32_t)t; }
            } else {
                if ((0xB6DBu >> sn) & 1u) e2 = 1.0f;
                if ((sn & 3) == 0) e3 = exp2fx((f32)CHD[(sn >> 2) & 3] * (1.0f / 12.0f));
            }
        }
        sn = (int)(v->u[2] % 3u);
        k1 = sn == 0 ? DK(0.16f) : sn == 1 ? DK(0.12f) : DK(0.035f);
        k2 = DK(0.22f);
        svf_set(&sa, DFC[sn] * cm * exp2fx((pitch - 60.0f) * 0.04f), DQ[sn], isr);
        svf_set(&sb, 2200.0f * cm, 0.9f, isr);
        w1 = d * e3; w2 = w1 * 1.1892f; w3 = w1 * 1.4983f; w4 = 0.5f + 2.5f * dr;   /* the chord's three carriers, the FM index */
        break;
    case 3:
        w0 = exp2fx(isr * (2.5f + 7.0f * dr)); e3 *= BK(3.0f / (0.4f + 2.0f * dr));
        w1 = minf(d * 2.0f * (1.0f + 5.0f * (1.0f - e3) * (1.0f - e3)), 0.3f);
        w2 = tt >= 0.55f ? 1.0f : 0.0f;
        k1 = DK(1.8f); k2 = DK(0.03f);
        { f32 c3 = cm * cm * 1.5f;                  /* (CUTOFF here swept a piano whose modes sit under it: twice the octaves, same middle) */
            svf_set(&sa, 2600.0f * c3, 0.8f, isr); svf_set(&sb, 1200.0f * c3, 0.8f, isr); }
        break;
    case 4:
        p3 += sb16 * 0.5f * (1.0f / 7.0f); p3 -= (f32)(int)p3;
        sn = STEP(p3, 7);
        if ((uint32_t)sn != v->q[0]) { v->q[0] = (uint32_t)sn; if ((0x29u >> sn) & 1u) e1 = 1.0f; }   /* 3 + 2 + 2 */
        k1 = DK(0.55f);
        break;
    case 5:
        w0 = 0.1f + 3.0f * dr;
        for (k = 0; k < 4; k++) a[k] = clampf(a[k] * 0.999f + noise_s(&v->u[0]) * w0 * 0.004f, -1.5f, 1.5f);
        for (k = 0; k < 4; k++) ci[k] = minf(d * exp2fx((CLU[k + 1] * (0.35f + 1.2f * dr) + a[k]) * (1.0f / 12.0f)), 0.3f);
        k1 = 1.0f - DK(1.1f);
        svf_set(&sa, 700.0f * cm * (0.35f + 1.65f * p5), 0.8f, isr);
        break;
    case 6:
        w0 = sb16 * 0.5f * (1.0f / 8.0f); w1 = w0 * (1.0f + 0.004f + 0.06f * dr);
        p4 += w0; p4 -= (f32)(int)p4; p5 += w1; p5 -= (f32)(int)p5;
        sn = STEP(p4, 8);
        if ((uint32_t)sn != v->q[0]) { v->q[0] = (uint32_t)sn; e2 = 1.0f; if (sn == 0) e1 = 1.0f; }
        sn = STEP(p5, 8);
        if ((uint32_t)sn != v->q[1]) { v->q[1] = (uint32_t)sn; e3 = 1.0f; }
        bcap = maxf(0.05f, (0.5f / (7.0f * d + 1.0e-4f) - 1.0f) * 0.159f);     /* the bell's FM index kept under Nyquist: no fold-back on high notes */
        w2 = d * 2.0f * exp2fx((f32)ARP[v->q[0] & 7u] * (1.0f / 12.0f));
        w3 = d * 2.003f * exp2fx((f32)ARP[v->q[1] & 7u] * (1.0f / 12.0f));
        k1 = DK(1.4f); k2 = DK(0.28f);
        svf_set(&sa, 3500.0f * cm, 0.8f, isr);
        break;
    default:
        for (k = 0; k < 3; k++) {
            static const uint8_t LN[3] = {5, 7, 9}, MK[3] = {0x0D, 0x29, 0x51};
            static const f32 DR[3] = {0.0f, 0.045f, -0.032f};
            f32 *c = k == 0 ? &p3 : k == 1 ? &p4 : &p5;
            *c += sb16 * 0.5f * (1.0f / (f32)LN[k]) * (1.0f + dr * DR[k]); *c -= (f32)(int)*c;
            sn = STEP(*c, LN[k]);
            if ((uint32_t)sn != v->q[k]) {
                v->q[k] = (uint32_t)sn;
                if ((MK[k] >> sn) & 1u) { a[k] = 1.0f; if (k == 0) v->u[1] = (uint32_t)SCL[(sn * 3) % 5]; else if (k == 1) v->u[2] = (uint32_t)SCL[(sn * 3 + 1) % 5]; else v->q[3] = (uint32_t)SCL[(sn * 3 + 2) % 5]; }
            }
        }
        e1 = a[0]; e2 = a[1]; e3 = a[2];
        w0 = minf(d * exp2fx((f32)(int)v->u[1] * (1.0f / 12.0f)), 0.3f); w1 = minf(d * 2.0f * exp2fx((f32)(int)v->u[2] * (1.0f / 12.0f)), 0.3f);
        w2 = minf(d * 0.5f * exp2fx((f32)(int)v->q[3] * (1.0f / 12.0f)), 0.3f);
        k1 = DK(0.9f); k2 = DK(0.35f);
        svf_set(&sa, 1800.0f * cm, 0.9f, isr);
        break;
    }

    for (i = 0; i < n; i++) {
        f32 nz = noise_s(&v->u[0]), y = 0.0f, x, z, lo, bp, lo2, bp2;
        switch (algo) {
        case 0:                                  /* a Prophet pair: two detuned pulses, a four-pole low-pass */
            x = pulse_bl(p0, d, w1) + pulse_bl(p1, d * w0, w2);
            SVF_TICK(sa, &s[0], x * 0.5f, lo, bp);
            SVF_TICK(sb, &s[2], lo, lo2, bp2);
            y = lo2 * 2.0f;
            ADV(p0, d); ADV(p1, d * w0);
            break;
        case 1:                                  /* a Martenot: two sines, two saws, a slow attack */
            SVF_TICK(sa, &s[0], (saw_bl(p2, w3) + saw_bl(p3, w4)) * 0.5f, lo, bp);
            y = (0.4f * (tsin(p0) + tsin(p1)) + 0.55f * lo) * e1;
            e1 += (1.0f - e1) * k1;
            ADV(p0, w1); ADV(p1, w2); ADV(p2, w3); ADV(p3, w4);
            break;
        case 2:
            if (v->u[1] == 0u) {                 /* a gated filter on white noise */
                SVF_TICK(sa, &s[0], nz, lo, bp);
                x = sn == 0 ? lo * 4.0f : sn == 1 ? bp * sa.k * 1.6f : (nz - sa.k * bp - lo) * 0.7f;
                y = x * e1; e1 *= k1;
            } else {                             /* the looped four chords on three FM carriers */
                x = tsin(p4) * w4;
                z = tsin(p0 + x) + 0.7f * tsin(p1 + x) + 0.6f * tsin(p2 + x);
                SVF_TICK(sb, &s[2], z * 0.4f, lo, bp);
                y = lo * (0.3f + 0.7f * e2) * 1.6f; e2 *= k2;
                ADV(p0, w1); ADV(p1, w2); ADV(p2, w3); ADV(p4, w1);
            }
            break;
        case 3:                                  /* a piano's modes and hammer, and a squeal that grows */
            x = e1 * e1;
            z = tsin(p0) * e1 + 0.4f * tsin(p1) * x + 0.22f * tsin(p2) * x * e1;
            SVF_TICK(sb, &s[2], nz * e4, lo2, bp2);
            SVF_TICK(sa, &s[0], z + lo2 * 3.0f, lo, bp);
            if (w2 > 0.5f) e2 = minf(e2 * w0, 1.5f);
            y = lo * 0.9f + softclip(tsin(p3) * e2 * 3.0f) * 0.55f;
            ADV(p0, d); ADV(p1, d * 2.01f); ADV(p2, d * 3.03f); ADV(p3, w1);
            e1 *= k1; e4 *= k2;
            break;
        case 4:                                  /* a distorted saw pair into a filter that follows its own level */
            if ((i & 7) == 0) { svf_set(&sa, 250.0f * cm * (1.0f + (1.5f + 14.0f * dr) * e2), 4.5f, isr); sb = sa; }
            x = softclip((saw_bl(p0, d) + 0.8f * saw_bl(p1, d * 1.005f)) * 3.0f * e1);
            e2 += (absf(x) - e2) * (absf(x) > e2 ? 0.02f : 0.00015f);
            SVF_TICK(sa, &s[0], x, lo, bp);
            SVF_TICK(sb, &s[2], lo, lo2, bp2);
            y = lo2 * 1.2f;
            ADV(p0, d); ADV(p1, d * 1.005f);
            e1 *= k1;
            break;
        case 5:                                  /* a cluster of saws that swells, five voices walking */
            x = saw_bl(p0, d) + saw_bl(p1, ci[0]) + saw_bl(p2, ci[1]) + saw_bl(p3, ci[2]) + saw_bl(p4, ci[3]);
            SVF_TICK(sa, &s[0], x, lo, bp);
            y = lo * (0.45f + 0.55f * p5) * 0.3f;
            p5 += (1.0f - p5) * k1;
            ADV(p0, d); ADV(p1, ci[0]); ADV(p2, ci[1]); ADV(p3, ci[2]); ADV(p4, ci[3]);
            break;
        case 6:                                  /* an FM bell, and two arps of one loop at two speeds */
            x = tsin(p0 + minf(0.5f + 2.2f * e1, bcap) * tsin(p1)) * e1;
            z = tsin(p2 + 0.9f * e2 * tsin(p2)) * e2 + tsin(p3 + 0.9f * e3 * tsin(p3)) * e3;
            SVF_TICK(sa, &s[0], x * 0.6f + z * 0.5f, lo, bp);
            y = lo;
            ADV(p0, d * 2.0f); ADV(p1, d * 7.0f); ADV(p2, w2); ADV(p3, w3);
            e1 *= k1; e2 *= k2; e3 *= k2;
            break;
        default:                                 /* two piano voices and a horn, on three loops */
            z = tsin(p0) + 0.3f * tsin(p0 * 2.0f) * e1;
            x = tsin(p1) + 0.3f * tsin(p1 * 2.0f) * e2;
            SVF_TICK(sa, &s[0], z * e1 * 0.5f + x * e2 * 0.4f + saw_bl(p2, w2) * e3 * 0.4f, lo, bp);
            y = lo * 1.2f;
            ADV(p0, w0); ADV(p1, w1); ADV(p2, w2);
            e1 *= k1; e2 *= k1; e3 *= k2;
            break;
        }
        if (sp > 0.003f) {                       /* SPACE: the chain, fed back through a one-pole */
            z = y + fb * s[13];
            for (k = 0; k < 4; k++) { f32 w = 0.68f * z + ap[k]; ap[k] = z - 0.68f * w; z = w; }
            s[13] += (z - s[13]) * 0.4f;
            y = y * (1.0f - 0.4f * sp) + z * sp * 0.7f;
        }
        out[i] = softclip(y) * nrm;
    }
    v->ph[0] = p0; v->ph[1] = p1; v->ph[2] = p2; v->ph[3] = p3; v->ph[4] = p4; v->ph[5] = p5;
    if (algo != 5) { a[0] = e1; a[1] = e2; a[2] = e3; a[3] = e4; }
}

/* ---- picture: the Kid A range is in every algorithm; one scene in front of it ---- */
static const int16_t PN[4][3] = {{58, 132, 46}, {108, 104, 54}, {160, 128, 48}, {204, 152, 34}};     /* apex x, y, half base; base y 192 */
static const int16_t PF[4][3] = {{36, 148, 40}, {88, 132, 36}, {140, 140, 44}, {190, 134, 38}};      /* the far range, base y 170 */
static const uint8_t RT[5][7] = {{30, 17, 17, 30, 20, 18, 17}, {31, 4, 4, 4, 4, 4, 31}, {14, 17, 16, 23, 17, 17, 14}, {17, 17, 17, 31, 17, 17, 17}, {31, 4, 4, 4, 4, 4, 4}};
static f32 hop, hop_t, lev_s, glow[10], mut[3], mtg[3];
static uint32_t seen_n;

static uint32_t hs(uint32_t x) { x ^= x >> 16; x *= 0x45D9F3Bu; x ^= x >> 16; x *= 0x45D9F3Bu; return x ^ (x >> 16); }
static f32 hf(uint32_t x) { return (f32)(hs(x) & 1023u) * (1.0f / 1023.0f); }

static SMALL void range(uint32_t seed)           /* white peaks, grain, one band at full ink; still, the grain re-rolls on a note */
{
    int i;
    for (i = 0; i < 4; i++) g_fill((const f32[]){(f32)PF[i][0], (f32)PF[i][1], (f32)(PF[i][0] - PF[i][2]), 170.0f, (f32)(PF[i][0] + PF[i][2]), 170.0f}, 3, 0.3f);
    g_rect(0.0f, 150.0f, 240.0f, 13.0f, 1.0f);
    g_mode(G_PAINT);
    for (i = 0; i < 4; i++) {
        f32 x = (f32)PN[i][0], y = (f32)PN[i][1], w = (f32)PN[i][2], o = 0.2f * w, h = 192.0f - y;
        g_fill((const f32[]){x, y, x - w, 192.0f, x + o, 192.0f}, 3, 0.86f);
        g_fill((const f32[]){x, y, x + o, 192.0f, x + w, 192.0f}, 3, 0.52f);
        g_fill((const f32[]){x, y, x - 0.3f * w, y + 0.32f * h, x + 0.22f * w, y + 0.26f * h}, 3, 0.98f);
    }
    for (i = 0; i < 36; i++) {                   /* Artex grain, only where a face is */
        f32 x = 34.0f + 172.0f * hf(seed * 977u + (uint32_t)i), y = 112.0f + 74.0f * hf(seed * 631u + (uint32_t)i + 40u), top = 200.0f;
        int k;
        for (k = 0; k < 4; k++) top = minf(top, (f32)PN[k][1] + absf(x - (f32)PN[k][0]) * (192.0f - (f32)PN[k][1]) / (f32)PN[k][2]);
        if (y > top + 3.0f) g_rect(x, y, 2.2f, 1.4f, (i & 1) ? 0.98f : 0.55f);
    }
    g_mode(G_MAX);
}

static APART void sc_text(f32 t, f32 bt)         /* EVERYTH: one word of dot-matrix text that flickers, full on the pulse */
{
    int l, r, c, e, q = (int)(t * 10.0f);
    for (r = 0; r < 7; r++) {
        f32 a = bt < 0.2f ? 0.98f : 0.8f;
        if (hs((uint32_t)(q * 7 + r)) % 9u == 0u) a = 0.35f;
        for (l = 0; l < 5; l++) {
            unsigned bits = RT[l][r];
            f32 al = hs((uint32_t)(q * 5 + l) * 31u) % 11u == 0u ? 0.3f : a;
            for (c = 0; c < 5; c = e) {
                for (e = c; e < 5 && ((bits >> (4 - e)) & 1u); e++) {}
                if (e > c) g_rect(60.0f + (f32)(l * 24 + c * 4), 56.0f + (f32)(r * 5), (f32)((e - c) * 4) - 0.6f, 4.0f, al);
                else e = c + 1;
            }
        }
    }
}

static APART void sc_smudge(f32 t)               /* DISAPPR: grey smudges drifting slowly, two steps a second */
{
    int i, q = (int)(t * 2.0f);
    for (i = 0; i < 5; i++)
        g_glow(120.0f + 54.0f * tsin(fractf((f32)q * 0.011f * (1.0f + 0.3f * (f32)i) + 0.37f * (f32)i)),
               66.0f + 24.0f * tsin(fractf((f32)q * 0.017f + 0.5f * (f32)i)), 28.0f + 9.0f * (f32)(i & 1), 0.82f);
}

static void cor(int m, f32 h, f32 *xy)          /* corner m (clockwise from the top left) of a square about (120, 72) */
{
    xy[0] = 120.0f + (((m & 3) == 1 || (m & 3) == 2) ? h : -h); xy[1] = 72.0f + ((m & 3) >= 2 ? h : -h);
}

static APART void sc_maze(f32 t, uint32_t nn)    /* IDIOTEQ: four nested squares with a gap each, stubs, a dot walking a corridor */
{
    int i, k, s, q = (int)(t * 7.0f);
    f32 p[12], c0[2], c1[2], u, f;
    for (i = 0; i < 4; i++) {
        f32 h = 14.0f + 11.0f * (f32)i;
        s = (i * 3 + 1) & 3;
        cor(s, h, c0); cor(s + 1, h, c1);
        p[0] = c0[0] + (c1[0] - c0[0]) * 0.62f; p[1] = c0[1] + (c1[1] - c0[1]) * 0.62f;
        for (k = 1; k < 5; k++) cor(s + k, h, &p[2 * k]);
        p[10] = c0[0] + (c1[0] - c0[0]) * 0.38f; p[11] = c0[1] + (c1[1] - c0[1]) * 0.38f;
        g_poly(p, 6, 0, 1.3f, 0.85f);
        if (i < 3) g_line(120.0f + ((i & 1) ? h : -h), 72.0f + 7.0f * (f32)(i - 1), 120.0f + ((i & 1) ? h + 11.0f : -h - 11.0f), 72.0f + 7.0f * (f32)(i - 1), 1.3f, 0.85f);
    }
    k = (int)((nn + (uint32_t)(q >> 5)) % 3u);
    u = (f32)((q + (int)nn * 5) & 31) * 0.125f; s = (int)u & 3; f = u - (f32)(int)u;
    cor(s, 19.5f + 11.0f * (f32)k, c0); cor(s + 1, 19.5f + 11.0f * (f32)k, c1);
    g_disc(c0[0] + (c1[0] - c0[0]) * f, c0[1] + (c1[1] - c0[1]) * f, 2.8f, 1.0f);
}

static APART void sc_doodle(uint32_t nn)         /* KARMA: a scribble, a paper plane and three motorway arrows that mutate on a note */
{
    int i;
    f32 p[28];
    for (i = 0; i < 14; i++) {
        f32 an = (f32)i * 0.18f, r = 4.0f + 1.5f * (f32)i + 5.0f * hf(nn * 29u + (uint32_t)i);
        p[2 * i] = 62.0f + r * cos_turns(an); p[2 * i + 1] = 72.0f + r * sin_turns(an);
    }
    g_poly(p, 14, 0, 1.1f, 0.8f);
    g_poly((const f32[]){152.0f, 78.0f, 206.0f, 54.0f, 178.0f, 90.0f, 170.0f, 80.0f}, 4, 1, 1.2f, 0.8f);
    for (i = 0; i < 3; i++) {
        f32 m = (f32)(int)(mut[i] * 4.0f) * 0.25f, x = 90.0f + 30.0f * (f32)i, bd = 8.0f * (m - 0.5f), ln = 10.0f + 5.0f * m;
        f32 an = 0.09f + 0.07f * m, dx = ln * sin_turns(an), dy = ln * cos_turns(an);
        g_poly((const f32[]){x, 108.0f, x + bd, 90.0f, x, 72.0f}, 3, 0, 2.2f, 0.85f);
        g_line(x, 72.0f, x - dx, 72.0f + dy, 2.2f, 0.85f); g_line(x, 72.0f, x + dx, 72.0f + dy, 2.2f, 0.85f);
    }
}

static APART void sc_led(f32 lev)                /* PARANOI: ten hanging strands of dots, lit from the bottom by the voices */
{
    int j, r;
    for (j = 0; j < 10; j++) {
        int rows = 7 + (int)(hs((uint32_t)j * 7u + 3u) % 5u), lit = (int)(sat(glow[j]) * 4.0f) * rows / 4;
        f32 x = 54.0f + 14.7f * (f32)j;
        g_rect(x - 0.4f, 28.0f, 0.8f, 8.0f + 7.0f * (f32)rows, 0.2f);
        for (r = 0; r < rows; r++) g_rect(x - 1.2f, 34.0f + 7.0f * (f32)r - 1.2f, 2.4f, 2.4f, r >= rows - lit ? 0.84f : 0.2f + 0.2f * lev);
    }
}

static APART void sc_lidar(f32 t, f32 lev)       /* CLIMBNG: a dot cloud that is a rotating blob, denser as it gets louder */
{
    int i, cnt = 14 + (int)(lev * 50.0f);
    f32 rot = fractf((f32)(int)(t * 8.0f) * 0.011f);
    for (i = 0; i < cnt; i++) {
        f32 th = hf((uint32_t)i * 3u + 1u) + rot, z = 2.0f * hf((uint32_t)i * 3u + 2u) - 1.0f, rd = sqrtfx(1.0f - z * z), rr = 40.0f * (0.75f + 0.5f * hf((uint32_t)i * 3u + 3u));
        f32 z3 = rd * sin_turns(th);
        g_rect(120.0f + rr * rd * cos_turns(th) * (1.0f + 0.2f * z3) - 1.3f, 74.0f + rr * z * 0.9f - 1.3f, 2.6f, 2.6f, 0.72f + 0.26f * (0.5f + 0.5f * z3));
    }
}

static APART void sc_wax(f32 t)                  /* RECKONR: seven blobs, each with a drip that runs down and starts again */
{
    int i, q = (int)(t * 6.0f);
    for (i = 0; i < 7; i++) {
        f32 x = 60.0f + 20.0f * (f32)i, y0 = 40.0f + 22.0f * hf((uint32_t)i * 5u + 3u), len = (f32)(int)(6.0f + 50.0f * fractf((f32)q * 0.0045f + 0.27f * (f32)i));
        g_rect(x - 2.2f, y0, 4.4f, len, 0.78f);
        g_disc(x, y0, (6.0f + 5.0f * hf((uint32_t)i * 7u + 1u)) * (1.0f + 0.3f * hop), 0.9f);
        g_disc(x, y0 + len, 3.4f, 0.9f);
    }
}

static void tree(f32 x, f32 yb, f32 h, f32 w, f32 a)
{
    g_fill((const f32[]){x, yb - h, x - 0.8f * w, yb - 0.5f * h, x + 0.8f * w, yb - 0.5f * h}, 3, a);
    g_fill((const f32[]){x, yb - 0.75f * h, x - w, yb, x + w, yb}, 3, a);
}

static APART void sc_trees(f32 t, uint32_t nn)   /* BLOOM: three rows of trees, each paler and smaller, fog between, eyes in the far fog */
{
    static const f32 LV[3] = {0.25f, 0.1f, 0.0f};
    int l, i, cnt, q = (int)(t * 8.0f);
    for (l = 0; l < 3; l++) {
        cnt = 7 - 2 * l;
        g_mode(G_PAINT);
        for (i = 0; i < cnt; i++)
            tree(36.0f + 168.0f / (f32)(cnt - 1) * (f32)i + 8.0f * hf((uint32_t)(l * 17 + i)), 170.0f + 10.0f * (f32)l, 30.0f + 16.0f * (f32)l + 12.0f * hf((uint32_t)(l * 19 + i + 3)), 8.0f + 3.0f * (f32)l, LV[l]);
        g_mode(G_MAX);
        if (l < 2) g_fillv((const f32[]){0.0f, 120.0f + 20.0f * (f32)l, 240.0f, 120.0f + 20.0f * (f32)l, 240.0f, 190.0f, 0.0f, 190.0f}, 4, 120.0f + 20.0f * (f32)l, 0.0f, 190.0f, 0.62f - 0.12f * (f32)l);
    }
    if (q & 7) {
        f32 x = 60.0f + 120.0f * hf(nn * 7u + 1u);
        g_disc(x, 152.0f, 1.4f, 0.98f); g_disc(x + 6.0f, 152.0f, 1.4f, 0.98f);
    }
}

/* the battery: the snow line under the range, a thin band of the same bone as long as the charge. On USB power
 * a glint travels along it; on a low battery it blinks */
static APART void snowline(const Vis *vis)
{
    f32 w = 6.0f + 80.0f * sat(vis->batt);
    if (vis->batt < 0.0f) return;
    g_rect(120.0f - w, 195.0f, 2.0f * w, 2.0f, 0.6f * batt_blink(vis));
    if (vis->batt_usb)
        g_rect(120.0f - w + (2.0f * w - 14.0f) * (f32)((int)(vis->t * 8.0f) % 12) * (1.0f / 11.0f), 194.0f, 14.0f, 4.0f, 1.0f);
}

static SMALL void a_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, j, k;
    f32 t = vis->t, dt = vis->dt, fade = 0.3f + 0.7f * (f32)(int)(absf(2.0f * vis->algo_t - 1.0f) * 3.0f) * (1.0f / 3.0f), lev;

    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = (f32)(int)(sat(lev_s * 2.0f) * 4.0f) * 0.25f;
    if (vis->notes != seen_n) { seen_n = vis->notes; hop_t = 1.0f; for (k = 0; k < 3; k++) mtg[k] = hf(seen_n * 3u + (uint32_t)k); }
    hop_t = maxf(0.0f, hop_t - dt * 2.5f); hop = (f32)(int)(hop_t * 4.0f + 0.99f) * 0.25f;
    for (k = 0; k < 3; k++) mut[k] += (mtg[k] - mut[k]) * minf(1.0f, dt * 3.0f);
    for (j = 0; j < 10; j++) glow[j] = maxf(0.0f, glow[j] - dt * 1.2f);
    for (j = 0; j < NVOICE; j++)
        if (vis->v[j].on) {
            int g = iclamp((vis->v[j].note % 12) * 10 / 12, 0, 9);
            glow[g] = maxf(glow[g], 0.3f + 0.7f * sat(vis->v[j].env));
        }

    g_dim(fade);
    range(seen_n & 63u);
    switch (algo) {
    case 0: sc_text(t, vis->beat); break;
    case 1: sc_smudge(t); break;
    case 2: sc_maze(t, seen_n); break;
    case 3: sc_doodle(seen_n); break;
    case 4: sc_led(lev); break;
    case 5: sc_lidar(t, lev); break;
    case 6: sc_wax(t); break;
    default: sc_trees(t, seen_n); break;
    }
    g_dim(1.0f);
    snowline(vis);
}

const InstDef inst_amnesiac = {
    "LETHE",
    {218, 226, 200},
    {"CUTOFF", "WOBBLE", "DRIFT", "SPACE"},
    {"ORDER", "VANISH", "MACHINE", "BADGE", "CIRCUIT", "ASCEND", "TALLY", "CORAL"},
    {{35, 30, 50, 10}, 0, {12, 50, 85, 40}, {0, 55, 0, 0}, {22, 4, 30, 55}, {0, 3, 1, 60}, {0, 0, 0}},
    0.28f,
    a_block, a_note, a_render, 0, a_draw,
};
