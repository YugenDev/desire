/* AMNESIAC: Radiohead, one rebuilt sound per algorithm, one scene for all. Every reference is from the research notes
 * (rh.md). Confidence: V = the band or its engineer said it, S = press or Wikipedia, W = weak (a search snippet),
 * U = unverified and NOT used, MINE = my own build where the sources give no settings. Sources: BBC = Jonny and Colin
 * on BBC Radio 3, 2001 (V); WP-x = the Wikipedia page of the album or song x; FM = Factmag, "OK Computer gear" 2017 (S);
 * C74 = Cycling '74 interview with Jonny Greenwood (V). Pictures are generic shapes: no logo, no cover art, no
 * likeness. One ink, a bleached bone (OK Computer: "the colour of bleached bone", WP-OKC S; the exact hue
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
 * Picture, one scene for all eight (our own designs, no existing artwork or character): an icy valley of jagged
 * peaks, still between notes, a small fire far off on the horizon, and two creatures. The warden, a tall hunched
 * shadow of stacked rounded slabs with arms to the ground and two thin slits for a face, sways slowly and leans on
 * each note. The mourner sits on a rock, two branching horns swept back, its face in its hands; a bead of light
 * falls from them on each note.
 *   K1 CUTOFF the fire's size   K2 WOBBLE the warden's sway   K3 DRIFT the snowfall
 *   K4 SPACE  the depth of the light: the fire's halo, the slits, the beads
 * Small things move, in steps of 2 to 10 a second.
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

/* ---- picture: an icy valley, a far fire, the warden and the mourner; every shape is our own ---- */
#define NBEAD 8
static const f32 FAR[6][3] = {{30, 116, 30}, {62, 132, 22}, {98, 108, 32}, {138, 126, 24}, {170, 96, 34}, {207, 122, 28}};   /* apex x, y, half base; base y 162 */
static const f32 WAR[11][5] = {                  /* x0, y0, x1, y1, width: slabs of the warden, back to front */
    {52, 112, 34, 150, 11}, {34, 150, 32, 186, 10},                                  /* the far arm */
    {50, 176, 48, 187, 15}, {70, 176, 74, 187, 15},                                  /* legs */
    {52, 166, 72, 169, 19}, {46, 153, 68, 147, 17}, {45, 134, 76, 125, 24}, {40, 114, 70, 95, 29},   /* hips to hump */
    {81, 107, 93, 112, 18},                                                          /* the head, low and forward */
    {74, 112, 98, 142, 13}, {98, 142, 100, 185, 11},                                 /* the near arm */
};
static f32 hop_t, lev_s, bead[NBEAD];            /* (bead: seconds since it fell; 0 = none) */
static uint32_t seen_n;

static uint32_t hs(uint32_t x) { x ^= x >> 16; x *= 0x45D9F3Bu; x ^= x >> 16; x *= 0x45D9F3Bu; return x ^ (x >> 16); }
static f32 hf(uint32_t x) { return (f32)(hs(x) & 1023u) * (1.0f / 1023.0f); }

static SMALL void peaks(void)                    /* jagged ice: a pale far range, one tall face behind the warden, a low shard right */
{
    int i;
    for (i = 0; i < 6; i++) {
        f32 x = FAR[i][0], y = FAR[i][1], w = FAR[i][2], h = 162.0f - y;
        g_fill((const f32[]){x, y, x - w, 162.0f, x + w, 162.0f}, 3, 0.2f);
        g_fill((const f32[]){x + 0.3f * w, y + 0.12f * h, x + 0.14f * w, y + 0.45f * h, x + 0.62f * w, y + 0.5f * h}, 3, 0.2f);   /* a broken shoulder */
    }
    g_mode(G_PAINT);
    g_fill((const f32[]){64.0f, 62.0f, 18.0f, 168.0f, 70.0f, 168.0f}, 3, 0.74f);
    g_fill((const f32[]){64.0f, 62.0f, 70.0f, 168.0f, 112.0f, 168.0f}, 3, 0.45f);
    g_fill((const f32[]){36.0f, 98.0f, 20.0f, 168.0f, 58.0f, 168.0f}, 3, 0.6f);
    g_fill((const f32[]){92.0f, 106.0f, 76.0f, 140.0f, 104.0f, 150.0f}, 3, 0.62f);
    g_fill((const f32[]){214.0f, 126.0f, 194.0f, 168.0f, 214.0f, 168.0f}, 3, 0.42f);
    g_fill((const f32[]){214.0f, 126.0f, 214.0f, 168.0f, 224.0f, 168.0f}, 3, 0.26f);
    g_mode(G_MAX);
    g_line(22.0f, 168.0f, 112.0f, 168.0f, 1.0f, 0.3f);      /* the snow plain */
    g_line(98.0f, 176.0f, 150.0f, 176.0f, 1.0f, 0.16f);
    g_line(24.0f, 193.0f, 216.0f, 193.0f, 1.2f, 0.34f);
}

static APART void snow(f32 t, f32 drift)         /* K3: how much of it; each flake steps on its own beat */
{
    int i, cnt = 2 + (int)(drift * 13.0f);
    for (i = 0; i < cnt; i++) {
        int q = (int)(t * 2.0f + hf((uint32_t)i * 5u + 2u));
        f32 y = 30.0f + (f32)(((int)(hf((uint32_t)i * 5u) * 132.0f) + q * 3) % 132);
        f32 x = 30.0f + (f32)(int)(180.0f * hf((uint32_t)i * 5u + 1u)) + (f32)((q + i) & 1) * 1.5f;
        g_rect(x, y, 1.8f, 1.8f, (i & 1) ? 0.8f : 0.5f);
    }
}

static APART void fire(f32 t, f32 cut, f32 depth, f32 lev)   /* K1: the flame's size; K4: how far its light reaches */
{
    int q = (int)(t * 5.0f);
    f32 h = 6.0f + 13.0f * cut + 4.0f * lev, w = 2.5f + 0.24f * h, f = (f32)((int)(hs((uint32_t)q) % 5u) - 2);
    g_glow(128.0f, 158.0f, 10.0f + 22.0f * depth, 0.3f + 0.35f * depth);
    g_fill((const f32[]){128.0f - w, 161.0f, 128.0f + w, 161.0f, 128.0f + f, 161.0f - h}, 3, 0.82f);
    g_fill((const f32[]){128.0f - 0.5f * w, 161.0f, 128.0f + 0.5f * w, 161.0f, 128.0f - 0.5f * f, 161.0f - 0.55f * h}, 3, 1.0f);
    g_line(120.0f, 162.0f, 136.0f, 162.0f, 1.6f, 0.7f);
    g_line(124.0f, 167.0f, 132.0f, 167.0f, 1.0f, 0.2f + 0.4f * depth);   /* on the ice */
}

/* the warden: a shadow of stacked rounded slabs, each with a thin rim. Only the upper body moves (less of the panel
 * to send): it sways, and leans forward on a note */
static APART void warden(int sway, int lean, f32 depth)
{
    f32 dx = (f32)(sway + lean), dy = (f32)(lean / 2), x, y;
    int i, k;
    g_mode(G_PAINT);
    for (i = 0; i < 11; i++) {
        f32 p[4];
        for (k = 0; k < 4; k += 2) {
            f32 up = WAR[i][k + 1] < 120.0f ? 1.0f : 0.0f;
            p[k] = WAR[i][k] + up * dx; p[k + 1] = WAR[i][k + 1] + up * dy;
        }
        g_line(p[0], p[1], p[2], p[3], WAR[i][4], 0.34f);
        g_line(p[0], p[1], p[2], p[3], WAR[i][4] - 2.4f, 0.06f);
    }
    g_mode(G_MAX);
    x = 84.0f + dx; y = 107.0f + dy;             /* two thin cold slits: its only face */
    g_line(x, y, x + 5.0f, y + 2.0f, 1.6f, 0.75f + 0.25f * depth);
    g_line(x + 9.0f, y + 3.6f, x + 13.0f, y + 5.2f, 1.6f, 0.75f + 0.25f * depth);
}

static void limb(const f32 *xy, int n, f32 w, f32 a)   /* a pale stroke with a dark cut around it */
{
    g_mode(G_PAINT);
    g_poly(xy, n, 0, w + 3.0f, 0.03f);
    g_poly(xy, n, 0, w, a);
    g_mode(G_MAX);
}

static APART void mourner(void)                  /* seated on a rock, bowed, face in its hands; two horns sweep back */
{
    g_fill((const f32[]){162.0f, 192.0f, 171.0f, 175.0f, 203.0f, 172.0f, 216.0f, 192.0f}, 4, 0.28f);
    limb((const f32[]){194.0f, 173.0f, 165.0f, 170.0f, 160.0f, 191.0f}, 3, 4.0f, 0.45f);      /* the far leg */
    g_poly((const f32[]){180.0f, 122.0f, 183.0f, 105.0f, 193.0f, 92.0f, 207.0f, 86.0f, 221.0f, 89.0f}, 5, 0, 2.2f, 0.7f);   /* the horns */
    g_poly((const f32[]){193.0f, 92.0f, 195.0f, 80.0f, 203.0f, 72.0f}, 3, 0, 1.4f, 0.6f);
    g_poly((const f32[]){184.0f, 123.0f, 192.0f, 109.0f, 204.0f, 102.0f, 216.0f, 103.0f, 224.0f, 112.0f}, 5, 0, 2.8f, 0.88f);
    g_poly((const f32[]){204.0f, 102.0f, 214.0f, 95.0f}, 2, 0, 1.5f, 0.74f);
    limb((const f32[]){196.0f, 171.0f, 198.0f, 152.0f, 190.0f, 138.0f}, 3, 11.0f, 0.6f);      /* the curved back */
    limb((const f32[]){197.0f, 173.0f, 169.0f, 162.0f, 172.0f, 190.0f}, 3, 5.0f, 0.74f);      /* the near leg */
    g_disc(182.0f, 128.0f, 7.0f, 0.62f);
    limb((const f32[]){191.0f, 140.0f, 171.0f, 159.0f, 175.0f, 138.0f}, 3, 4.0f, 0.8f);       /* elbow on the knee */
    limb((const f32[]){175.0f, 137.0f, 176.0f, 126.0f}, 2, 4.5f, 0.95f);                      /* the hands, over the face */
    limb((const f32[]){176.0f, 137.0f, 182.0f, 128.0f}, 2, 4.0f, 0.95f);
}

static APART void beads(f32 depth)               /* tears as falling light: one drops from the hands on each note */
{
    int i;
    for (i = 0; i < NBEAD; i++) {
        f32 u, x, y, a = 0.75f + 0.25f * depth, side = 8.0f + 3.0f * (f32)(i % 6);
        if (bead[i] <= 0.0f) continue;
        u = (f32)(int)(bead[i] * 10.0f) * (1.0f / 12.0f);     /* ten steps a second */
        if (u < 1.0f) {
            x = 175.0f - side * u; y = 139.0f + 51.0f * u * u;
            g_line(x + 1.0f, y - 1.0f - 7.0f * u, x, y, 1.2f, 0.4f);
            g_disc(x, y, 2.0f, a);
        } else
            g_ellipse(175.0f - side, 191.0f, 5.0f, 1.6f, 0.0f, 0.6f * a);
    }
}

static SMALL void a_draw(const Vis *vis)
{
    f32 t = vis->t, dt = vis->dt, fade = 0.3f + 0.7f * (f32)(int)(absf(2.0f * vis->algo_t - 1.0f) * 3.0f) * (1.0f / 3.0f);
    f32 depth = sat(vis->k[3]), lev;
    int i, sway;

    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = (f32)(int)(sat(lev_s * 2.0f) * 3.0f) * (1.0f / 3.0f);
    for (i = 0; i < NBEAD; i++)
        if (bead[i] > 0.0f) { bead[i] += dt; if (bead[i] > 1.6f) bead[i] = 0.0f; }
    if (vis->notes != seen_n) { seen_n = vis->notes; hop_t = 1.0f; bead[seen_n % NBEAD] = 0.001f; }
    hop_t = maxf(0.0f, hop_t - dt * 2.0f);
    sway = (int)((1.2f + 3.0f * vis->k[1]) * tsin(fractf(t * 0.07f)));   /* K2 */

    g_dim(fade);
    peaks();
    fire(t, sat(vis->k[0]), depth, lev);
    snow(t, sat(vis->k[2]));
    warden(sway, hop_t > 0.4f ? 4 : 0, depth);
    mourner();
    beads(depth);
    g_dim(1.0f);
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
