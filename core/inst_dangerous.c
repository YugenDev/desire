/* DANGEROUS: the whole Michael Jackson discography, one rebuilt sound and one stage per algorithm. The slot is
 * called DANGEROUS for the 1991 album; the algorithms run through the eras. Every reference is from the
 * research notes (mj.md); what they do not give is marked UNVERIFIED. All pictures are generic objects: no
 * face, no likeness, no cover art, no logo.
 *
 *   K1 CUTOFF  the filter or formants (x0.5 .. x2) of the algorithm
 *   K2 DECAY   how long its envelopes run (x0.3 .. x2)
 *   K3 SWING   the delay of the algorithm's second event (20 to 200 ms; for BLACK the lag of off-beat steps)
 *   K4 DRIVE   distortion, FM index, or bit crunch
 *
 * ROCKWYU  "Rock with You" (Off the Wall 1979): Fender Rhodes (Wolinski). FM tine with a decaying index and a
 *          bell partial; the 7x partial, the index and the re-strike are my own build (UNVERIFIED). Clavinet and
 *          bottles on the track are UNVERIFIED and left out. Stage: dark stage, a laser line, sequins.
 * BILLIE   "Billie Jean" (Thriller 1982): Yamaha CS-80 chords, single saw, LPF ~305 Hz, soft attack, the filter
 *          opening on each chord; a distorted synth bass doubling the tonic (Minimoog per MusicRadar); Swedien's
 *          dead kick (front head off, blanket) and cracking snare (one SM57). Sources: Sound On Sound "Bruce
 *          Swedien recording Michael Jackson", MusicRadar "thriller synth sounds", Wikipedia. Stage: paving tiles
 *          that light under each note, a hotel sign.
 * THRILLR  "Thriller": ARP 2600 bass (Marinelli): detuned saw + square, cutoff ~150 Hz, resonance about half,
 *          decay ~100 ms; a LinnDrum LM-1 tom hit hard to one side (MusicRadar). Stage: graveyard, a pale moon
 *          (the moon is UNVERIFIED), a red jacket on a hanger (the jacket is documented wardrobe), a rising hand.
 * BEATIT   "Beat It": the intro is the Synclavier II FM "Phased Gong" factory preset, darkened, with a timpani
 *          layered (Wikipedia, MusicRadar). Ratios and the phasing detune are inferred (UNVERIFIED). Stage: a diner
 *          at night (documented), a gong on its frame.
 * HUMAN    "Human Nature": CS-80 chords (Porcaro, Paich) and an Emulator I vocal sample; the Emulator I is an 8-bit
 *          sampler: a saw through two formant filters, quantised to few bits (the saw is not a recording, the
 *          vowels are textbook values). Stage: still life, the wardrobe: sequined glove, white socks, black loafers.
 * PYT      "P.Y.T." (Thriller): ARP 2600 bass, Minimoog (Boddicker) and a vocoder (Swedien). Here the vocoder: a
 *          saw carrier through three band filters that follow a syllable pattern. Stage: abstract colour panels
 *          ("Don't Stop 'Til You Get Enough", from the video notes) and the vocoder's band bars (UNVERIFIED pairing).
 * SMOOTH   "Smooth Criminal" (Bad 1987): Synclavier, synths, muted piano, drum machine (Bottrell); the Holophonic
 *          heartbeat and breath panned left to right (Chevlen). Here the heartbeat is a lub-dub thump whose level
 *          sweeps up across 5 s: the voice is mono, so the pan is its amplitude. Stage: three faceless silhouettes
 *          leaning at 45 degrees and a fedora (1930s "Club 30s"), and from "Bad" a tiled platform and a buckle.
 * BLACK    "Black or White" and "Jam" (Dangerous 1991): Emulator III drum loops (Bottrell), live cowbell and
 *          shakers; the swing is Teddy Riley's new jack swing (MusicRadar). Pattern, tuning and the cowbell pitches
 *          (540 and 800 Hz, a drum-machine habit) are mine (UNVERIFIED). Stage: "Jam": a chain-link fence, a hoop
 *          and a ball, on an empty court.
 * SCREAM   "Scream" (HIStory 1995): a noise intro, heavy sub-bass, a raw clipped electronic feel (Jam & Lewis).
 *          Stage: the black and white spaceship set (Romanek, Foden): a corridor with round hatches; through the far
 *          hatch the HIStory statue, a faceless silver colossus on a plinth under a black-red sky.
 * Not used: Jupiter-8 pad, Wanna Be Startin' Somethin', Remember the Time, Blood on the Dance Floor, Invincible.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[NALGO] = {0.65f, 0.26f, 1.73f, 1.8f, 0.71f, 1.0f, 0.96f, 0.85f, 0.46f};
static const f32 VOW[4][3] = {{300.0f, 870.0f, 2240.0f}, {730.0f, 1090.0f, 2440.0f}, {270.0f, 2290.0f, 3010.0f}, {570.0f, 840.0f, 2410.0f}};
#define ADV(p, inc) do { (p) += (inc); (p) -= (f32)(int)(p); } while (0)
#define DK(t) exp2fx(-1.4427f * isr / ((t) * ts))

static void d_block(const Blk *b) { (void)b; }

static void d_note(Voice *v, const Blk *b)
{
    int i;
    if (!v->u[0]) v->u[0] = 0x0DA46E40u + v->idx * 3571u;
    if (v->env < 0.001f) {
        for (i = 0; i < 14; i++) v->s[i] = 0.0f;
        for (i = 0; i < 6; i++) v->ph[i] = i == 1 ? v->r1 : i == 2 ? v->r2 : 0.0f;
    }
    v->s[6] = v->s[7] = 1.0f;                    /* every note is a new hit */
    v->s[8] = v->s[9] = v->s[10] = 0.0f;
    if (b->algo >= 6) v->s[11] = v->s[12] = v->s[13] = 0.0f;
    if (b->algo == 6) v->s[10] = 1.0f;           /* the first lub */
    if (b->algo == 7) v->s[6] = v->s[7] = 0.0f;  /* the loop starts on its first step */
}

static void d_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i, sy = (int)v->s[9], ev;
    f32 c = b->k[0], dcy = b->k[1], sw = b->k[2], dr = b->k[3], isr = b->isr, nrm = LEVEL[algo];
    f32 pitch = v->pitch + b->bend, ts = 0.3f + 1.7f * dcy, cm = exp2fx(2.0f * c - 1.0f), dl = 0.02f + 0.18f * sw, per = 1.0e6f;
    f32 e1 = v->s[6], e2 = v->s[7], ta = v->s[8], e3 = v->s[10], x1 = v->s[11], x2 = v->s[12], x3 = v->s[13];
    f32 d1 = 0.999f, d2 = 0.999f, d3 = 0.999f, g = 0.0f, g2 = 0.0f, g3 = 0.0f, rate = 0.0f;
    f32 d = minf(mtof(pitch) * isr, 0.3f), ds = minf(mtof(pitch - 24.0f) * isr, 0.3f);
    f32 pa = v->ph[0], pb = v->ph[1], pc = v->ph[2], pd = v->ph[3], pe = v->ph[4], pf = v->ph[5];
    Svf sa, sb, sc;

    switch (algo) {
    case 0:                                      /* ROCKWYU */
        d1 = DK(1.4f); d2 = DK(0.35f); svf_set(&sa, 2600.0f * cm, 0.8f, isr); g = 0.3f + 1.8f * dr;
        break;
    case 1:                                      /* BILLIE */
        d1 = DK(0.05f); d2 = DK(0.45f); d3 = DK(0.09f); g = onepole_k(0.02f, 1.0f / isr);
        svf_set(&sa, 305.0f * cm * exp2fx(2.4f * e2), 1.6f, isr); svf_set(&sb, 520.0f * cm, 0.9f, isr); svf_set(&sc, 2300.0f, 1.3f, isr);
        break;
    case 2:                                      /* THRILLR */
        d1 = DK(0.1f); d2 = DK(0.1f); d3 = DK(0.16f); g = 150.0f * cm * (1.0f + 3.0f * e2);
        svf_set(&sa, g, 2.2f, isr); svf_set(&sb, g, 0.8f, isr);
        break;
    case 3:                                      /* BEATIT */
        d1 = DK(2.6f); d2 = DK(0.8f); d3 = DK(0.22f); g = 1.5f + 4.0f * dr; g2 = clampf(mtof(pitch - 24.0f), 40.0f, 110.0f);
        svf_set(&sa, 700.0f * cm, 0.9f, isr);
        break;
    case 4:                                      /* HUMAN */
        d1 = DK(3.0f); g = sat((ta - dl) * 6.0f); g2 = exp2fx(c - 0.5f); g3 = 4.0f + 124.0f * (1.0f - dr) * (1.0f - dr);
        svf_set(&sa, lerpf(VOW[0][0], VOW[1][0], g) * g2, 6.0f, isr); svf_set(&sb, lerpf(VOW[0][1], VOW[1][1], g) * g2, 8.0f, isr);
        break;
    case 5:                                      /* PYT */
        d1 = DK(2.5f); d3 = DK(0.09f); per = 0.12f; g2 = exp2fx(c - 0.5f); g = 0.5f + 3.0f * dr;
        if (x1 < 1.0f) { x1 = VOW[0][0]; x2 = VOW[0][1]; x3 = VOW[0][2]; }
        x1 += (VOW[sy & 3][0] * g2 - x1) * 0.35f; x2 += (VOW[sy & 3][1] * g2 - x2) * 0.35f; x3 += (VOW[sy & 3][2] * g2 - x3) * 0.35f;
        svf_set(&sa, x1, 8.0f, isr); svf_set(&sb, x2, 8.0f, isr); svf_set(&sc, x3, 10.0f, isr);
        break;
    case 6:                                      /* SMOOTH */
        d1 = DK(0.5f); d2 = DK(0.16f); d3 = DK(0.12f); g = 0.2f + 1.3f * dr;
        svf_set(&sa, 1800.0f * cm, 0.9f, isr); svf_set(&sb, 600.0f, 0.8f, isr);
        break;
    case 7:                                      /* BLACK */
        d1 = DK(0.12f); d2 = DK(0.14f); d3 = DK(0.035f); rate = clampf(b->bpm, 40.0f, 240.0f) * (1.0f / 15.0f) * isr;
        g = exp2fx((pitch - 60.0f) * (0.5f / 12.0f)); g2 = clampf(mtof(pitch - 24.0f), 38.0f, 100.0f);
        svf_set(&sa, 1100.0f * g * cm, 1.5f, isr); svf_set(&sb, 5000.0f * cm, 0.7f, isr);
        break;
    default:                                     /* SCREAM */
        d1 = DK(0.6f); d3 = DK(1.5f); svf_set(&sa, 300.0f * cm * exp2fx(4.0f * sat(ta * 2.5f / ts)), 1.8f, isr);
        break;
    }

    for (i = 0; i < n; i++) {
        f32 nz = noise_s(&v->u[0]), y = 0.0f, x, lo, bp, lo2, bp2, bp3;
        ta += isr;
        ev = ta >= dl + (f32)sy * per;
        if (ev) sy++;
        switch (algo) {
        case 0:                                  /* a Rhodes: the tine's FM and its bell partial */
            x = tsin(pa + g * e2 * tsin(pb)) + 0.2f * e2 * tsin(pc);
            SVF_TICK(sa, &v->s[0], x, lo, bp);
            y = softclip(lo * (1.0f + 2.5f * dr)) * e1;
            ADV(pa, d); ADV(pb, d); ADV(pc, d * 7.0f);
            e1 *= d1; e2 *= d2;
            break;
        case 1:                                  /* CS-80 saw, Minimoog bass, dead kick, snare crack */
            SVF_TICK(sa, &v->s[0], saw_bl(pa, d) * x1, lo, bp);
            SVF_TICK(sb, &v->s[2], softclip(saw_bl(pb, d * 0.5f) * (1.5f + 9.0f * dr)), lo2, bp2);
            SVF_TICK(sc, &v->s[4], nz, x, bp3);
            y = lo * 2.2f + lo2 * 0.7f + tsin(pf) * e1 + bp3 * e3 * 0.5f;
            ADV(pa, d); ADV(pb, d * 0.5f); ADV(pf, (48.0f + 120.0f * e1) * isr);
            e1 *= d1; e2 *= d2; e3 *= d3; x1 += (1.0f - x1) * g;
            break;
        case 2:                                  /* ARP 2600: saw + square into a 24 dB low-pass, a LinnDrum tom */
            x = saw_bl(pa, d * 0.5f) + pulse_bl(pb, d * 0.503f, 0.5f);
            SVF_TICK(sa, &v->s[0], x, lo, bp);
            SVF_TICK(sb, &v->s[2], lo, lo2, bp2);
            y = softclip(lo2 * (3.0f + 8.0f * dr)) * e1 * 0.8f + tsin(pf) * e3 * 0.7f;
            ADV(pa, d * 0.5f); ADV(pb, d * 0.503f); ADV(pf, (95.0f + 95.0f * e3) * isr);
            e1 *= d1; e2 *= d2; e3 *= d3;
            break;
        case 3:                                  /* Synclavier II "Phased Gong", darkened, and a timpani */
            x = tsin(pa + g * e2 * tsin(pb)) + tsin(pc + g * e2 * tsin(pd));
            SVF_TICK(sa, &v->s[0], x, lo, bp);
            y = lo * 0.6f * e1 + (tsin(pf) + nz * e3 * 0.15f) * e3 * 0.9f;
            ADV(pa, d); ADV(pb, d * 1.4142f); ADV(pc, d * 1.0045f); ADV(pd, d * 1.4142f * 1.0045f); ADV(pf, g2 * (1.0f + 0.8f * e3) * isr);
            e1 *= d1; e2 *= d2; e3 *= d3;
            break;
        case 4:                                  /* an 8-bit sampled voice: formants and few bits */
            x = saw_bl(pa, d) + 0.8f * saw_bl(pb, d * 1.004f);
            x = (f32)ifloor(x * g3 + 0.5f) / g3;
            SVF_TICK(sa, &v->s[0], x, lo, bp);
            SVF_TICK(sb, &v->s[2], x, lo2, bp2);
            y = (bp + 0.7f * bp2) * e1 * 0.35f;
            ADV(pa, d); ADV(pb, d * 1.004f);
            e1 *= d1;
            break;
        case 5:                                  /* a vocoder: a saw carrier, three bands, a syllable gate */
            x = softclip((saw_bl(pa, d) + 0.8f * saw_bl(pb, d * 1.006f)) * g);
            SVF_TICK(sa, &v->s[0], x, lo, bp);
            SVF_TICK(sb, &v->s[2], x, lo2, bp2);
            SVF_TICK(sc, &v->s[4], x, lo, bp3);
            if (ev) e3 = 1.0f;
            y = (bp + 0.7f * bp2 + 0.4f * bp3) * (0.35f + 0.65f * e3) * e1 * 0.3f + nz * e3 * 0.03f;
            ADV(pa, d); ADV(pb, d * 1.006f);
            e1 *= d1; e3 *= d3;
            break;
        case 6:                                  /* muted FM piano, bass, a heartbeat that swells and a breath */
            x1 += isr;
            if (x1 >= 0.9f) { x1 -= 0.9f; e3 = 1.0f; x3 = 0.0f; }
            if (x3 == 0.0f && x1 >= dl + 0.1f) { x3 = 1.0f; x2 = 0.7f; }
            SVF_TICK(sa, &v->s[0], tsin(pa + g * e2 * tsin(pb)) * e1, lo, bp);
            SVF_TICK(sb, &v->s[2], nz * (0.5f + 0.5f * tsin(ta * 0.35f)), lo2, bp2);
            y = lo * 0.8f + softclip(tsin(pc) * (1.5f + 6.0f * dr)) * (0.3f + 0.7f * e1) * 0.35f
                + tsin(pf) * (e3 + x2) * (0.3f + 0.7f * fractf(ta * 0.2f)) * 0.8f + lo2 * 0.15f;
            ADV(pa, d); ADV(pb, d); ADV(pc, ds); ADV(pf, 50.0f * isr);
            e1 *= d1; e2 *= d2; e3 *= d3; x2 *= d3;
            break;
        case 7: {                                /* Emulator III-like loop: kick, cowbell, shaker on swung steps */
            int s;
            f32 fr;
            x1 += rate;
            if (x1 >= 16.0f) x1 -= 16.0f;
            s = ifloor(x1); fr = x1 - (f32)s;
            if ((!(s & 1) || fr >= 0.5f * sw) && (f32)(s + 1) != x2) {
                x2 = (f32)(s + 1);
                if ((0x0411 >> s) & 1) { e1 = 1.0f; pf = 0.0f; }
                if ((0x4444 >> s) & 1) e2 = 1.0f;
                if ((0xAAAA >> s) & 1) e3 = 1.0f;
            }
            x = pulse_bl(pc, minf(540.0f * g * isr, 0.3f), 0.5f) + pulse_bl(pd, minf(800.0f * g * isr, 0.3f), 0.5f);
            SVF_TICK(sa, &v->s[0], x, lo, bp);
            SVF_TICK(sb, &v->s[2], nz, lo2, bp2);
            y = softclip(tsin(pf) * e1 * (1.2f + 5.0f * dr)) * 0.9f + bp * e2 * 0.12f + (nz - lo2) * e3 * 0.35f;
            ADV(pc, 540.0f * g * isr); ADV(pd, 800.0f * g * isr); ADV(pf, g2 * (1.0f + 1.5f * e1) * isr);
            e1 *= d1; e2 *= d2; e3 *= d3;
            break;
        }
        default:                                 /* a noise intro, then a heavy clipped sub */
            SVF_TICK(sa, &v->s[0], nz, lo, bp);
            if (ev) e3 = 1.0f;
            y = bp * e1 * 0.5f + softclip(tsin(pf) * e3 * (4.0f + 30.0f * dr)) * 0.9f;
            ADV(pf, ds);
            e1 *= d1; e3 *= d3;
            break;
        }
        out[i] = y * nrm;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pc; v->ph[3] = pd; v->ph[4] = pe; v->ph[5] = pf;
    v->s[6] = e1; v->s[7] = e2; v->s[8] = ta; v->s[9] = (f32)sy; v->s[10] = e3; v->s[11] = x1; v->s[12] = x2; v->s[13] = x3;
}

/* ---- picture: one stage per algorithm, one ink ramp. Big shapes stay still; the small ones answer to notes ---- */
static f32 flare, lev_s, hop, tl[18];
static uint32_t seen_n;

static APART void sc_rock(f32 t, f32 fl)         /* ROCKWYU: stage truss, lamps, a laser, sequins */
{
    int i, hit = (int)(t * 6.0f) % 28;
    g_line(10.0f, 8.0f, 230.0f, 8.0f, 3.0f, 0.75f);
    g_disc(60.0f, 18.0f, 8.0f, 0.85f); g_disc(180.0f, 18.0f, 8.0f, 0.85f);
    g_line(8.0f, 154.0f, 232.0f, 60.0f + 14.0f * (f32)((int)(t * 1.5f) % 6), 1.6f, 0.95f);
    for (i = 0; i < 28; i++) g_disc(18.0f + (f32)((i * 37) % 204), 120.0f + (f32)((i * 53) % 90), (i == hit || (fl > 0.5f && i % 5 == 0)) ? 2.6f : 1.6f, (i == hit || (fl > 0.5f && i % 5 == 0)) ? 1.0f : 0.4f);
    g_line(0.0f, 214.0f, 240.0f, 214.0f, 2.0f, 0.5f);
}

static APART void sc_billie(f32 lev)             /* BILLIE: tiles that light, a hotel sign */
{
    int i;
    g_poly((const f32[]){58.0f, 20.0f, 182.0f, 20.0f, 182.0f, 66.0f, 58.0f, 66.0f}, 4, 1, 2.4f, 0.7f + 0.3f * lev);
    g_text(120.0f, 32.0f, "HOTEL", 22.0f, 2.6f, 0.7f + 0.3f * lev, 1);
    for (i = 0; i < 18; i++) {
        f32 x = 22.0f + (f32)(i % 6) * 34.0f, y = 122.0f + (f32)(i / 6) * 34.0f;
        g_rect(x, y, 32.0f, 28.0f, 0.16f);
        if (tl[i] > 0.0f) g_rect(x, y, 32.0f, 28.0f, 0.95f * tl[i]);
    }
}

static APART void sc_thriller(f32 lev)           /* THRILLR: graveyard, moon, red jacket on a hanger, a hand */
{
    int i;
    f32 len = 8.0f + (f32)(int)(lev * 4.0f) * 5.0f;
    g_disc(176.0f, 62.0f, 26.0f, 0.78f);
    g_mode(G_PAINT);
    g_disc(168.0f, 56.0f, 4.0f, 0.55f); g_disc(184.0f, 70.0f, 5.0f, 0.55f); g_disc(180.0f, 50.0f, 2.5f, 0.55f);
    g_mode(G_MAX);
    g_line(0.0f, 200.0f, 240.0f, 200.0f, 2.0f, 0.8f);
    for (i = 0; i < 4; i++) {
        f32 x = 78.0f + (f32)i * 42.0f;
        g_rect(x - 12.0f, 172.0f, 24.0f, 28.0f, 0.72f); g_disc(x, 172.0f, 12.0f, 0.72f);
        g_mode(G_PAINT); g_line(x, 168.0f, x, 188.0f, 1.6f, 0.2f); g_line(x - 5.0f, 175.0f, x + 5.0f, 175.0f, 1.6f, 0.2f); g_mode(G_MAX);
    }
    g_line(113.0f, 200.0f, 116.0f, 200.0f - len, 4.0f, 0.9f);
    for (i = 0; i < 3; i++) g_line(116.0f, 200.0f - len, 110.0f + (f32)i * 6.0f, 192.0f - len, 1.6f, 0.9f);
    g_arc(62.0f, 54.0f, 5.0f, 0.5f, 1.3f, 1.8f, 0.9f); g_line(62.0f, 60.0f, 62.0f, 68.0f, 1.8f, 0.9f);
    g_poly((const f32[]){62.0f, 68.0f, 88.0f, 84.0f, 36.0f, 84.0f}, 3, 1, 1.8f, 0.95f);
    g_fill((const f32[]){44.0f, 84.0f, 80.0f, 84.0f, 84.0f, 150.0f, 40.0f, 150.0f}, 4, 0.9f);
    g_line(44.0f, 88.0f, 34.0f, 142.0f, 9.0f, 0.85f); g_line(80.0f, 88.0f, 90.0f, 142.0f, 9.0f, 0.85f);
    g_mode(G_PAINT); g_line(62.0f, 86.0f, 62.0f, 150.0f, 1.2f, 0.4f); g_mode(G_MAX);
}

static APART void sc_beatit(f32 t, f32 fl)       /* BEATIT: a diner at night, a gong */
{
    int i;
    g_poly((const f32[]){24.0f, 70.0f, 150.0f, 70.0f, 150.0f, 150.0f, 24.0f, 150.0f}, 4, 1, 2.5f, 0.9f);
    g_rect(26.0f, 72.0f, 122.0f, 76.0f, 0.12f);
    g_line(26.0f, 126.0f, 148.0f, 126.0f, 3.0f, 0.8f);
    g_text(87.0f, 36.0f, "DINER", 14.0f, 2.0f, (int)(t * 2.0f) & 1 ? 0.95f : 0.6f, 1);
    for (i = 0; i < 3; i++) {
        f32 x = 48.0f + (f32)i * 36.0f;
        g_ellipse(x, 176.0f, 10.0f, 3.5f, 0.0f, 0.85f); g_line(x, 179.0f, x, 206.0f, 2.5f, 0.7f); g_line(x - 9.0f, 207.0f, x + 9.0f, 207.0f, 2.5f, 0.7f);
    }
    g_line(176.0f, 44.0f, 176.0f, 214.0f, 4.0f, 0.7f); g_line(222.0f, 44.0f, 222.0f, 214.0f, 4.0f, 0.7f); g_line(174.0f, 44.0f, 224.0f, 44.0f, 4.0f, 0.7f);
    g_line(188.0f, 46.0f, 192.0f, 88.0f, 1.2f, 0.7f); g_line(210.0f, 46.0f, 206.0f, 88.0f, 1.2f, 0.7f);
    g_ring(199.0f, 110.0f, 24.0f, 3.5f, 0.95f); g_disc(199.0f, 110.0f, 21.0f, 0.35f);
    if (fl > 0.0f) g_ring(199.0f, 110.0f, 24.0f + 22.0f * (1.0f - fl), 1.4f, 0.6f * fl);
}

static APART void sc_human(f32 t, f32 fl)        /* HUMAN: sequined glove, white socks, black loafers */
{
    int i, hit = (int)(t * 5.0f) % 14;
    static const int8_t SQ[14][2] = {{-14, 8}, {0, 12}, {12, 8}, {-8, -4}, {6, -4}, {0, 22}, {-16, 22}, {14, 20}, {-22, -42}, {-8, -50}, {6, -50}, {20, -44}, {-34, 0}, {-2, -20}};
    g_ellipse(92.0f, 112.0f, 22.0f, 26.0f, 0.0f, 0.8f); g_rect(70.0f, 134.0f, 44.0f, 14.0f, 0.9f);
    g_line(76.0f, 96.0f, 70.0f, 64.0f, 9.0f, 0.8f); g_line(88.0f, 92.0f, 86.0f, 56.0f, 9.0f, 0.8f);
    g_line(98.0f, 92.0f, 102.0f, 58.0f, 9.0f, 0.8f); g_line(108.0f, 98.0f, 116.0f, 70.0f, 9.0f, 0.8f); g_line(72.0f, 116.0f, 46.0f, 100.0f, 10.0f, 0.8f);
    for (i = 0; i < 14; i++) g_disc(92.0f + (f32)SQ[i][0], 112.0f + (f32)SQ[i][1], (i == hit || (fl > 0.5f && !(i & 1))) ? 2.6f : 1.6f, (i == hit || (fl > 0.5f && !(i & 1))) ? 1.0f : 0.5f);
    g_rect(146.0f, 70.0f, 20.0f, 76.0f, 0.85f); g_ellipse(168.0f, 156.0f, 26.0f, 11.0f, 0.0f, 0.85f);
    g_rect(198.0f, 86.0f, 18.0f, 60.0f, 0.85f); g_ellipse(216.0f, 156.0f, 22.0f, 11.0f, 0.0f, 0.85f);
    g_mode(G_PAINT); g_line(146.0f, 76.0f, 166.0f, 76.0f, 1.4f, 0.3f); g_line(146.0f, 82.0f, 166.0f, 82.0f, 1.4f, 0.3f); g_mode(G_MAX);
    for (i = 0; i < 2; i++) {
        f32 x = 62.0f + (f32)i * 70.0f;
        g_ellipse(x, 200.0f, 26.0f, 9.0f, 2.4f, 0.9f); g_line(x - 8.0f, 196.0f, x + 8.0f, 196.0f, 2.5f, 0.9f); g_ring(x, 196.0f, 2.4f, 1.0f, 0.95f);
        g_rect(x - 26.0f, 203.0f, 8.0f, 5.0f, 0.8f);
    }
    g_line(0.0f, 214.0f, 240.0f, 214.0f, 1.6f, 0.4f);
}

static APART void sc_pyt(f32 t, f32 lev)         /* PYT: abstract colour panels, the vocoder's bands */
{
    int i;
    f32 act = 0.3f + 0.7f * sat(lev * 2.0f);
    g_poly((const f32[]){14.0f, 30.0f, 110.0f, 18.0f, 104.0f, 150.0f, 20.0f, 160.0f}, 4, 1, 2.0f, 0.35f);
    g_poly((const f32[]){130.0f, 30.0f, 226.0f, 40.0f, 176.0f, 150.0f}, 3, 1, 2.0f, 0.35f);
    g_ring(120.0f, 110.0f, 40.0f, 2.0f, 0.3f);
    for (i = 0; i < 10; i++) {
        f32 h = 10.0f + (f32)(int)((0.5f + 0.5f * tsin(t * (0.5f + 0.13f * (f32)i) + 0.21f * (f32)i)) * act * 7.0f) * 14.0f;
        g_rect(31.0f + (f32)i * 17.0f, 210.0f - h, 10.0f, h, 0.9f);
    }
}

static APART void sc_smooth(f32 beat)            /* SMOOTH: three faceless silhouettes at 45 degrees, a fedora, the heartbeat, a buckle, platform tiles */
{
    int i;
    for (i = 0; i < 3; i++) {
        f32 fx = 44.0f + (f32)i * 58.0f;
        g_line(fx + 16.0f, 194.0f, fx + 46.0f, 164.0f, 11.0f, 0.85f);
        g_line(fx + 16.0f, 194.0f, fx + 2.0f, 210.0f, 6.0f, 0.85f); g_line(fx + 16.0f, 194.0f, fx + 30.0f, 210.0f, 6.0f, 0.85f);
        g_line(fx + 44.0f, 168.0f, fx + 68.0f, 172.0f, 5.0f, 0.85f);
        g_disc(fx + 54.0f, 156.0f, 7.0f, 0.85f);
    }
    g_fill((const f32[]){178.0f, 70.0f, 184.0f, 50.0f, 208.0f, 50.0f, 214.0f, 70.0f}, 4, 0.85f); g_ellipse(196.0f, 72.0f, 32.0f, 7.0f, 0.0f, 0.95f);
    g_mode(G_PAINT); g_line(180.0f, 64.0f, 212.0f, 64.0f, 3.0f, 0.4f); g_mode(G_MAX);
    g_ring(40.0f, 50.0f, 3.0f + 12.0f * beat, 1.6f, 0.95f - 0.6f * beat); g_disc(40.0f, 50.0f, 3.0f, 0.9f);
    g_line(70.0f, 40.0f, 150.0f, 40.0f, 8.0f, 0.7f); g_poly((const f32[]){100.0f, 28.0f, 120.0f, 28.0f, 120.0f, 52.0f, 100.0f, 52.0f}, 4, 1, 2.6f, 0.95f);
    g_line(104.0f, 40.0f, 118.0f, 40.0f, 2.0f, 0.95f);
    for (i = 0; i < 8; i++) g_rect(8.0f + (f32)i * 29.0f, 218.0f, 27.0f, 14.0f, 0.2f);
}

static APART void sc_black(f32 hp)               /* BLACK: "Jam": a chain-link fence, a hoop, a ball on an empty court */
{
    int i;
    f32 by = 200.0f - 280.0f * hp * (1.0f - hp);
    g_line(14.0f, 40.0f, 14.0f, 214.0f, 4.0f, 0.85f); g_line(226.0f, 40.0f, 226.0f, 214.0f, 4.0f, 0.85f); g_line(14.0f, 40.0f, 226.0f, 40.0f, 3.5f, 0.85f);
    for (i = 0; i < 8; i++) {
        f32 x = 14.0f + (f32)i * 28.0f, w = minf(80.0f, 226.0f - x);
        g_line(x, 40.0f, x + w, 40.0f + w, 1.0f, 0.3f);
        g_line(226.0f - (f32)i * 28.0f, 40.0f, 226.0f - (f32)i * 28.0f - minf(80.0f, 212.0f - (f32)i * 28.0f), 40.0f + minf(80.0f, 212.0f - (f32)i * 28.0f), 1.0f, 0.3f);
    }
    g_poly((const f32[]){96.0f, 60.0f, 144.0f, 60.0f, 144.0f, 100.0f, 96.0f, 100.0f}, 4, 1, 2.6f, 0.9f);
    g_poly((const f32[]){110.0f, 80.0f, 130.0f, 80.0f, 130.0f, 94.0f, 110.0f, 94.0f}, 4, 1, 1.6f, 0.8f);
    g_ellipse(120.0f, 112.0f, 16.0f, 4.0f, 2.6f, 0.95f);
    g_line(106.0f, 114.0f, 112.0f, 134.0f, 1.2f, 0.5f); g_line(120.0f, 116.0f, 120.0f, 138.0f, 1.2f, 0.5f); g_line(134.0f, 114.0f, 128.0f, 134.0f, 1.2f, 0.5f);
    g_ellipse(120.0f, 214.0f, 50.0f, 10.0f, 1.6f, 0.35f);
    g_ring(60.0f, by, 13.0f, 2.4f, 0.95f); g_line(47.0f, by, 73.0f, by, 1.4f, 0.9f); g_line(60.0f, by - 13.0f, 60.0f, by + 13.0f, 1.4f, 0.9f);
}

static APART void sc_scream(f32 beat)            /* SCREAM: the white corridor, round hatches, the colossus beyond */
{
    int i;
    static const int8_t FR[4][2] = {{116, 100}, {78, 66}, {50, 42}, {30, 26}};
    g_fill((const f32[]){4.0f, 12.0f, 44.0f, 46.0f, 44.0f, 178.0f, 4.0f, 212.0f}, 4, 0.1f);
    g_fill((const f32[]){236.0f, 12.0f, 196.0f, 46.0f, 196.0f, 178.0f, 236.0f, 212.0f}, 4, 0.1f);
    for (i = 0; i < 4; i++) {
        f32 hx = (f32)FR[i][0], hy = (f32)FR[i][1];
        g_poly((const f32[]){120.0f - hx, 112.0f - hy, 120.0f + hx, 112.0f - hy, 120.0f + hx, 112.0f + hy, 120.0f - hx, 112.0f + hy}, 4, 1, 1.8f, 0.75f);
    }
    g_line(4.0f, 12.0f, 90.0f, 78.0f, 1.2f, 0.4f); g_line(236.0f, 12.0f, 150.0f, 78.0f, 1.2f, 0.4f);
    g_line(4.0f, 212.0f, 90.0f, 146.0f, 1.2f, 0.4f); g_line(236.0f, 212.0f, 150.0f, 146.0f, 1.2f, 0.4f);
    g_ring(24.0f, 112.0f, 11.0f, 2.6f, 0.95f); g_disc(24.0f, 112.0f, 3.0f, 0.9f); g_ring(216.0f, 112.0f, 11.0f, 2.6f, 0.95f); g_disc(216.0f, 112.0f, 3.0f, 0.9f);
    g_mode(G_PAINT); g_disc(120.0f, 112.0f, 23.0f, 0.0f); g_mode(G_MAX);
    g_ring(120.0f, 112.0f, 24.0f, 3.4f, 0.95f);
    g_line(100.0f, 100.0f, 140.0f, 98.0f, 4.0f, 0.25f); g_line(104.0f, 108.0f, 136.0f, 106.0f, 3.0f, 0.25f);
    g_rect(112.0f, 124.0f, 16.0f, 6.0f, 0.85f); g_rect(116.0f, 106.0f, 8.0f, 18.0f, 0.9f); g_rect(113.0f, 102.0f, 14.0f, 4.0f, 0.9f); g_disc(120.0f, 97.0f, 3.2f, 0.9f);
    g_disc(120.0f, 78.0f, 3.0f, beat < 0.5f ? 0.95f : 0.3f);
}

static SMALL void d_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i;
    f32 t = vis->t, dt = vis->dt, fade = 0.3f + 0.7f * (f32)(int)(absf(2.0f * vis->algo_t - 1.0f) * 3.0f) * (1.0f / 3.0f), lev;

    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = (f32)(int)(sat(lev_s * 2.0f) * 4.0f) * 0.25f;
    if (vis->notes != seen_n) { seen_n = vis->notes; flare = 1.0f; hop = 1.0f; }
    flare = maxf(0.0f, flare - dt * 2.0f);
    hop = maxf(0.0f, hop - dt * 2.5f);
    for (i = 0; i < 18; i++) tl[i] = maxf(0.0f, tl[i] - dt * 1.6f);
    for (i = 0; i < NVOICE; i++)
        if (vis->v[i].on && vis->v[i].gate) tl[vis->v[i].note % 18] = 1.0f;

    g_dim(fade);
    switch (algo) {
    case 0: sc_rock(t, flare); break;
    case 1: sc_billie(lev); break;
    case 2: sc_thriller(lev); break;
    case 3: sc_beatit(t, flare); break;
    case 4: sc_human(t, flare); break;
    case 5: sc_pyt(t, lev); break;
    case 6: sc_smooth(vis->beat); break;
    case 7: sc_black(hop); break;
    default: sc_scream(vis->beat); break;
    }
    g_dim(1.0f);
}

const InstDef inst_dangerous = {
    "DANGEROUS",
    {222, 228, 240},
    {"CUTOFF", "DECAY", "SWING", "DRIVE"},
    {"ROCKWYU", "BILLIE", "THRILLR", "BEATIT", "HUMAN", "PYT", "SMOOTH", "BLACK", "SCREAM"},
    {{45, 55, 40, 30}, 0, {6, 60, 100, 78}, {0, 55, 0, 0}, {0, 3, 10, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    d_block, d_note, d_render, 0, d_draw,
};
