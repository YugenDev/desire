/* SPIRAL: Nine Inch Nails, one rebuilt sound and one scene per algorithm. Every reference is from the research notes
 * (nin.md): V = the artist or engineer said it, S = press or Wikipedia, W = weak (fan), U = unverified, MINE = my own
 * build where the sources give no settings. Pictures are generic shapes: no logo, no cover art, no faces. One ink, a
 * rust red-orange (MINE; the cover is rusted metal and plaster, S, DS).
 *
 *   K1 CUTOFF  the filter of the algorithm (x0.25 .. x4): the bass squelch, the pluck's brightness, the noise band
 *   K2 GRIT    drive into a soft clip that turns hard: Moulder's "tuned really low and really badly" (V, SOS), MINE as a knob
 *   K3 CRUSH   sample-rate reduction (hold 1 .. 18 samples) and bit depth (14 .. 6 bits): the bitcrushed kick (S, CL);
 *              Pretty Hate Machine's aliasing "buzzing noise when transposing sounds down" (S, PHM)
 *   K4 SQUASH  a fast compressor that lifts the tails: the 20:1 pumping mix, "all the buttons in" (V, SOS); MINE as a knob
 *
 * CLOSER   "Closer": a sine kick with a fast pitch drop, soft-clipped; a noise-burst clap; the bass is a saw plus square
 *          through a resonant low-pass with a fast envelope (S, CL; Rebuild 1 and 2). Pitch class picks the drum on top
 *          of the bass: C to E the kick, F to G# the clap, A to B both (MINE). No sample is used.
 * SPIRAL   Downward Spiral guitar noise: noise plus a saw into a hard clip, a resonance at the note standing in for the
 *          comb filter (a comb needs a delay line the voice does not hold, MINE), the pitch and cutoff sinking (S, DS).
 * VECTOR   the Prophet VS: four waves (saw, square, sine, triangle) crossfaded by a slow two-axis vector (S, MR-DS).
 * HURT     "Hurt": a plucked tritone pair, the second 90 ms later, over a slow noise bed (S, DS). Karplus-Strong needs a
 *          delay line, so each string is its ringing modes: noise into narrow band-passes (MINE).
 * FRAGILE  The Fragile: a damped modal "prepared piano" of inharmonic partials with a soft thump and a long tail
 *          (S, FR). The partial ratios and decays are MINE.
 * GHOSTS   Ghosts I-IV: ring-modulated noise, metallic found-object percussion and a quiet drone (S, GH). Hit rate MINE.
 * ZERO     Year Zero: stuttering saw and pulse, a noise-chosen pitch at each step, digital pops (V/S, YZ). Not Elektron.
 * INMOTN   "In Motion": a plucked saw bass, a square arp and a dry 909-style kick, four on the floor (W, RM).
 *
 * Pictures: three see-through dot-grid LED layers in parallax, lit by the notes (the Lights in the Sky tour, S): low,
 * middle and high notes each light their own layer, one column per pitch class, and a scan line sweeps them (the scan
 * is MINE). Behind them, a scene: CLOSER sepia film with gate weave, flicker and scratches (S, CL); SPIRAL a cracked
 * paint cell texture and a downward spiral (S, DS); VECTOR sliding LED tiles (U, MINE); HURT a root ring and a tritone
 * ring over a bed of grain (MINE); FRAGILE a fractal growth with falling dust (S, FR; the dust is U); GHOSTS VHS tracking
 * bars and static (common practice, MINE); ZERO a binary matrix that fades in with heat (S, YZ); INMOTN a 16-step row
 * with its kick pulse (MINE). Big shapes stay still between notes; noise is a few small blocks stepped 8 to 12 a second.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[NALGO] = {1.0f, 1.0f, 1.3f, 4.6f, 0.9f, 1.6f, 1.4f, 1.05f, 0.0f};
static const signed char ARP[4] = {0, 3, 7, 12};
#define ADV(p, inc) do { (p) += (inc); (p) -= (f32)(int)(p); } while (0)
#define DK(t) exp2fx(-1.4427f * isr / (t))

static void s_block(const Blk *b) { (void)b; }

static void s_note(Voice *v, const Blk *b)
{
    int i;
    if (!v->u[0]) v->u[0] = 0x4E494E01u + v->idx * 2713u;
    if (v->env < 0.001f) {
        for (i = 0; i < 14; i++) v->s[i] = 0.0f;
        for (i = 0; i < 4; i++) v->r[0].w[i] = v->r[1].w[i] = 0.0f;
        for (i = 0; i < 6; i++) v->ph[i] = i == 1 ? v->r1 : i == 2 ? v->r2 : 0.0f;
    }
    if (b->algo == 0 || b->algo == 7) v->ph[1] = 0.0f;           /* a kick starts at phase 0 */
    v->s[11] = v->s[12] = v->s[13] = v->r[1].w[3] = 1.0f;       /* four envelopes (or a clock) start full */
    v->r[1].w[1] = v->r[1].w[2] = 0.0f;                          /* a step counter and a one-shot flag */
}

static void s_render(Voice *v, const Blk *b, f32 *out, int n)
{
    f32 *s = v->s, *w = v->r[0].w, *x2 = v->r[1].w;
    int algo = b->algo, i, kc = v->note % 12, si;
    f32 isr = b->isr, cm = exp2fx(4.0f * b->k[0] - 2.0f), gr = b->k[1], cr = b->k[2], sq = b->k[3], tt = v->age;
    f32 pitch = v->pitch + b->bend, d, nrm = LEVEL[algo], sps = clampf(b->bpm, 40.0f, 240.0f) * (1.0f / 15.0f) * isr;
    f32 dr = 1.0f + 9.0f * gr * gr, hold = 1.0f + 17.0f * cr * cr, qn = exp2fx(14.0f - 8.0f * cr), iq = 1.0f / qn;
    f32 e1 = s[11], e2 = s[12], e3 = s[13], e4 = x2[3], ce = s[8], hc = s[9], hv = s[10];
    f32 p0 = v->ph[0], p1 = v->ph[1], p2 = v->ph[2], p3 = v->ph[3], p4 = v->ph[4];
    f32 k1 = 0.999f, k2 = 0.999f, k3 = 0.999f, k4 = 0.999f, w0 = 0.0f, w1 = 0.0f, w2 = 0.0f, w3 = 0.0f, kk = 0.0f, cl = 0.0f, fb = 0.0f;
    Svf sa, sb, sc, sd, se, sf;

    if (algo == 1) pitch -= 5.0f * sat(tt * 0.6f);               /* the spiral: down */
    d = minf(mtof(pitch) * isr, 0.3f);
    svf_set(&sa, 1000.0f, 1.0f, isr); sb = sc = sd = se = sf = sa;
    switch (algo) {
    case 0:
        k1 = DK(0.22f); k2 = DK(0.03f); k3 = DK(0.14f); k4 = DK(0.11f);
        kk = kc < 5 || kc > 8 ? 1.0f : 0.0f; cl = kc > 4 ? 1.0f : 0.0f;
        svf_set(&sa, 90.0f * cm * (1.0f + 9.0f * e3), 3.0f, isr);
        svf_set(&sb, 700.0f * cm, 0.8f, isr);
        svf_set(&sc, 1300.0f * cm, 1.4f, isr);
        break;
    case 1:
        k1 = DK(1.2f);
        svf_set(&sa, 2500.0f * cm * exp2fx(-1.5f * sat(tt * 0.5f)), 1.1f, isr);
        svf_set(&sb, mtof(pitch) * 2.0f, 12.0f, isr);
        break;
    case 2:
        k1 = DK(0.35f);
        fb = 0.5f + 0.5f * tsin(tt * 0.37f + v->r1); kk = 0.5f + 0.5f * tsin(tt * 0.23f + v->r2);
        w0 = (1.0f - fb) * (1.0f - kk); w1 = fb * (1.0f - kk); w2 = (1.0f - fb) * kk; w3 = fb * kk;   /* the vector's four corners */
        svf_set(&sa, 600.0f * cm * (1.0f + 2.0f * (1.0f - e1)), 1.1f, isr);
        break;
    case 3:
        k1 = DK(0.004f);
        if (x2[2] == 0.0f) e2 = 0.0f;
        svf_set(&sa, mtof(pitch), 150.0f, isr); svf_set(&sb, mtof(pitch) * 2.01f, 80.0f, isr);
        svf_set(&sc, mtof(pitch + 6.0f), 150.0f, isr); svf_set(&sd, mtof(pitch + 6.0f) * 2.005f, 80.0f, isr);
        svf_set(&se, 2000.0f * cm, 0.7f, isr); svf_set(&sf, 350.0f * cm, 0.8f, isr);
        break;
    case 4:
        k1 = DK(3.0f); k2 = DK(0.07f); d = minf(d, 0.05f);
        svf_set(&sa, 1400.0f * cm, 0.8f, isr); svf_set(&sb, 200.0f * cm, 0.8f, isr);
        break;
    case 5:
        k1 = DK(0.22f); w0 = minf(mtof(pitch) * 0.97f * isr, 0.4f); w1 = minf(mtof(pitch) * 2.41f * isr, 0.4f);
        svf_set(&sa, 2200.0f * cm, 2.0f, isr);
        break;
    case 6:
        k1 = 0.6f;
        svf_set(&sa, 1800.0f * cm, 1.2f, isr);
        break;
    default:
        k1 = DK(0.28f); k2 = DK(0.02f); k3 = DK(0.16f); k4 = DK(0.11f);
        svf_set(&sa, 150.0f * cm * (1.0f + 8.0f * e3), 1.2f, isr);
        svf_set(&sb, 2500.0f * cm, 1.0f, isr);
        break;
    }

    for (i = 0; i < n; i++) {
        f32 nz = noise_s(&v->u[0]), y = 0.0f, x, z, lo, bp, lo2, bp2;
        switch (algo) {
        case 0:                                  /* kick, clap and bass in one filter bed */
            ADV(p1, (45.0f + 240.0f * e2) * isr);
            SVF_TICK(sb, &s[2], softclip(tsin(p1) * e1 * 2.2f) * kk, lo, bp);
            z = nz * e4 * (tt < 0.033f && fractf(tt * 90.0f) > 0.6f ? 0.2f : 1.0f) * cl;
            SVF_TICK(sc, &s[4], softclip(z * 3.0f), lo2, bp2);
            SVF_TICK(sa, &s[0], saw_bl(p0, d * 0.5f) * 0.6f + pulse_bl(p2, d * 0.5f, 0.5f) * 0.4f, x, z);
            y = lo * 0.9f + bp2 * sc.k * 0.8f + softclip(x * 1.6f) * 0.55f;
            ADV(p0, d * 0.5f); ADV(p2, d * 0.5f);
            e1 *= k1; e2 *= k2; e3 *= k3; e4 *= k4;
            break;
        case 1:                                  /* noise and a saw, hard clipped, a resonance at the note */
            x = clampf((saw_bl(p0, d) * 0.6f + nz * (0.15f + 0.45f * e1)) * 5.0f, -1.0f, 1.0f);
            SVF_TICK(sa, &s[0], x, lo, bp);
            SVF_TICK(sb, &s[2], x, lo2, bp2);
            y = lo * 0.7f + bp2 * sb.k * 0.6f;
            ADV(p0, d); e1 *= k1;
            break;
        case 2:                                  /* four waves, one vector */
            x = w0 * saw_bl(p0, d) + w1 * pulse_bl(p1, d * 1.003f, 0.5f) + w2 * tsin(p2) + w3 * (4.0f * absf(p3 - 0.5f) - 1.0f);
            SVF_TICK(sa, &s[0], x, lo, bp);
            y = lo * (1.1f - e1);
            ADV(p0, d); ADV(p1, d * 1.003f); ADV(p2, d * 0.998f); ADV(p3, d * 1.002f);
            e1 *= k1;
            break;
        case 3:                                  /* two plucks, a tritone apart, over a noise bed */
            if (x2[2] == 0.0f && tt >= 0.09f) { x2[2] = 1.0f; e2 = 1.0f; }
            SVF_TICK(se, w, nz, lo, bp);
            x = lo * e1 * 8.0f; z = lo * e2 * 8.0f;
            SVF_TICK(sa, &s[0], x, lo, bp); y = bp * sa.k;
            SVF_TICK(sb, &s[2], x * 0.5f, lo, bp); y += 0.5f * bp * sb.k;
            SVF_TICK(sc, &s[4], z, lo, bp); y += bp * sc.k;
            SVF_TICK(sd, &s[6], z * 0.5f, lo, bp); y += 0.5f * bp * sd.k;
            SVF_TICK(sf, &w[2], nz, lo, bp);
            y += lo * 1.2f * (0.5f + 0.5f * tsin(tt * 0.17f));
            e1 *= k1; e2 *= k1;
            break;
        case 4:                                  /* inharmonic modes, the upper ones dying faster */
            z = e1 * e1; x = z * z;
            x = tsin(p0) * e1 + 0.45f * tsin(p1) * z + 0.3f * tsin(p2) * x + 0.2f * tsin(p3) * x * x;
            SVF_TICK(sb, &s[2], nz, lo2, bp2);
            SVF_TICK(sa, &s[0], x + (tsin(p4) * 0.6f + lo2 * 2.0f) * e2, lo, bp);
            y = lo * 0.9f;
            ADV(p0, d); ADV(p1, d * 2.76f); ADV(p2, d * 5.4f); ADV(p3, d * 8.93f); ADV(p4, d * 0.5f);
            e1 *= k1; e2 *= k2;
            break;
        case 5:                                  /* ring-modulated noise and a metallic ping, hit every 0.37 s */
            SVF_TICK(sa, &s[0], nz, lo, bp);
            si = (int)(tt * 2.7f);
            if ((f32)si != e2) { e2 = (f32)si; e1 = 1.0f; }
            x = tsin(p0) * 0.7f + 0.5f * tsin(p1);
            y = (bp * sa.k * x * 2.5f + tsin(p0) * tsin(p1) * 0.5f * e1) * (0.18f + e1);
            ADV(p0, w0); ADV(p1, w1);
            e1 *= k1;
            break;
        case 6:                                  /* a stutter: each 16th picks a pitch from noise and a 1, 2, 4 or 8 chop */
            e3 += sps;
            if (e3 >= 1.0f) {
                e3 -= 1.0f;
                z = nz * 9.0f; if (absf(z) < 3.0f) z = 0.0f;
                w[0] = minf(d * exp2fx(z * (1.0f / 12.0f)), 0.3f);
                x2[2] = (f32)(1 << ((int)(absf(nz) * 4.0f) & 3));
            }
            if (nz > 0.9998f) e1 = 1.0f;         /* a digital pop */
            x = saw_bl(p0, w[0]) * 0.6f + pulse_bl(p1, w[0] * 1.5f, 0.25f) * 0.4f;
            SVF_TICK(sa, &s[0], fractf(e3 * x2[2]) < 0.55f ? x : 0.0f, lo, bp);
            y = lo + e1 * 0.9f;
            ADV(p0, w[0]); ADV(p1, w[0] * 1.5f);
            e1 *= k1;
            break;
        default:                                 /* a 909 kick, a plucked saw bass and a square arp on the 16ths */
            e3 += sps;
            if (e3 >= 1.0f) {
                e3 -= 1.0f; si = (int)x2[1]; x2[1] += 1.0f;
                if ((si & 3) == 0) { e1 = e2 = 1.0f; p1 = 0.0f; }
                if ((0x9 >> (si & 3)) & 1) e4 = 1.0f;
                p4 = 1.0f; w[0] = exp2fx((f32)(ARP[si & 3] + 12) * (1.0f / 12.0f));
            }
            ADV(p1, (50.0f + 170.0f * e2) * isr);
            SVF_TICK(sa, &s[0], saw_bl(p0, d * 0.5f), lo, bp);
            SVF_TICK(sb, &s[2], pulse_bl(p2, minf(d * w[0], 0.3f), 0.5f), lo2, bp2);
            y = tsin(p1) * e1 + lo * 0.9f * (0.3f + e4) + lo2 * 0.3f * p4;
            ADV(p0, d * 0.5f); ADV(p2, minf(d * w[0], 0.3f));
            e1 *= k1; e2 *= k2; e4 *= k4; p4 *= k3 * 0.999f;
            break;
        }
        y = lerpf(softclip(y * dr), clampf(y * dr, -1.0f, 1.0f), gr);          /* GRIT */
        hc += 1.0f; if (hc >= hold) { hc -= hold; hv = y; }                       /* CRUSH: hold, then fewer bits */
        y = (f32)ifloor(hv * qn + 0.5f) * iq;
        ce += (absf(y) - ce) * (absf(y) > ce ? 0.05f : 0.0008f);                  /* SQUASH */
        out[i] = y * (1.0f + 3.0f * sq) / (1.0f + 10.0f * sq * ce) * nrm;
        tt += isr;
    }
    v->ph[0] = p0; v->ph[1] = p1; v->ph[2] = p2; v->ph[3] = p3; v->ph[4] = p4;
    s[8] = ce; s[9] = hc; s[10] = hv; s[11] = e1; s[12] = e2; s[13] = e3; x2[3] = e4;
}

/* ---- picture: three dot-grid layers and a scan line are in every algorithm; one scene behind them ---- */
static f32 hop, hop_t, glow[3][12], oxs[3], oxt[3], grow, heat, pbeat;
static uint32_t seen_n, hq_n;
static int beatn;
static uint8_t salt[112];

static uint32_t hs(uint32_t x) { x ^= x >> 16; x *= 0x45D9F3Bu; x ^= x >> 16; x *= 0x45D9F3Bu; return x ^ (x >> 16); }
static f32 hf(uint32_t x) { return (f32)(hs(x) & 1023u) * (1.0f / 1023.0f); }

static SMALL void leds(f32 ys)                   /* 3 layers x 12 columns (pitch classes): the register's layer lights from below */
{
    int l, j, r;
    for (l = 0; l < 3; l++) {
        int rows = 9 + l;
        f32 sp = 19.0f - 2.0f * (f32)l, ds = 2.0f + (f32)l, x0 = 120.0f - 5.5f * sp + (f32)ifloor(oxs[l] + 0.5f);
        for (j = 0; j < 12; j++) {
            f32 gq = (f32)(int)(sat(glow[l][j]) * 4.0f) * 0.25f;
            int up = gq > 0.0f ? (int)(gq * (f32)rows + 0.99f) : 0;
            for (r = 0; r < rows; r++) {
                f32 y = 206.0f - 3.0f * (f32)l - (f32)r * sp, a = r < up ? 0.7f + 0.12f * (f32)l : 0.13f;
                if (absf(y - ys) < 7.0f) a = maxf(a, 0.72f);
                g_rect(x0 + (f32)j * sp - ds * 0.5f, y - ds * 0.5f, ds, ds, a);
            }
        }
    }
}

static APART void sc_film(f32 t)                 /* sepia film: gate weave, flicker, scratches and dust, re-rolled 10 times a second */
{
    int i, q = (int)(t * 10.0f);
    f32 jx = (f32)(int)(hf((uint32_t)q * 7u) * 3.0f) - 1.0f, jy = (f32)(int)(hf((uint32_t)q * 13u + 1u) * 3.0f) - 1.0f, fl = (q & 1) ? 0.6f : 0.8f;
    g_poly((const f32[]){28.0f + jx, 26.0f + jy, 212.0f + jx, 26.0f + jy, 212.0f + jx, 214.0f + jy, 28.0f + jx, 214.0f + jy}, 4, 1, 2.0f, fl);
    for (i = 0; i < 10; i++) {
        g_rect(12.0f + jx, 30.0f + jy + (f32)i * 19.0f, 8.0f, 11.0f, 0.5f);
        g_rect(220.0f + jx, 30.0f + jy + (f32)i * 19.0f, 8.0f, 11.0f, 0.5f);
    }
    for (i = 0; i < 3; i++) {
        f32 x = 40.0f + 160.0f * hf((uint32_t)(q / 3) * 11u + (uint32_t)i);
        g_line(x, 28.0f + jy, x + 4.0f * hf((uint32_t)(q / 3) + 50u + (uint32_t)i), 212.0f + jy, 0.8f, 0.5f);
    }
    for (i = 0; i < 6; i++)
        g_disc(40.0f + 160.0f * hf((uint32_t)q * 3u + (uint32_t)i), 40.0f + 160.0f * hf((uint32_t)q * 5u + 9u + (uint32_t)i), 1.0f + 1.5f * hf((uint32_t)(q + i)), 0.6f);
}

static void cpt(int i, int j, f32 *xy)           /* a crack's corner: a jittered grid point, always the same */
{
    xy[0] = 6.0f + 46.0f * (f32)i + 24.0f * hf((uint32_t)(i * 7 + j));
    xy[1] = 24.0f + 38.0f * (f32)j + 20.0f * hf((uint32_t)(i * 7 + j + 50));
}

static APART void sc_crack(uint32_t notes)       /* cracked paint, static; a spiral that turns a notch with each note */
{
    int i, j;
    f32 p[56], a[2], c[2], rot = (f32)(notes % 27u) * 0.037f;
    for (j = 0; j < 5; j++)
        for (i = 0; i < 5; i++) {
            cpt(i, j, a);
            if (i < 4) { cpt(i + 1, j, c); g_line(a[0], a[1], c[0], c[1], 1.1f, 0.4f); }
            if (j < 4) { cpt(i, j + 1, c); g_line(a[0], a[1], c[0], c[1], 1.1f, 0.4f); }
        }
    for (i = 0; i < 28; i++) {
        f32 u = (f32)i * (1.0f / 27.0f), r = 4.0f + 90.0f * (1.0f - u), an = u * 2.6f + rot;
        p[2 * i] = 120.0f + r * cos_turns(an); p[2 * i + 1] = 118.0f + r * sin_turns(an);
    }
    g_poly(p, 28, 0, 2.0f, 0.78f);
}

static APART void sc_tiles(f32 t)                /* LED tiles sliding along five rows, two steps a second */
{
    int r, i, q = (int)(t * 2.0f);
    for (r = 0; r < 5; r++) {
        f32 off = (f32)((q * (r + 2) * 7) % 42) * ((r & 1) ? -1.0f : 1.0f), y = 36.0f + 34.0f * (f32)r;
        for (i = -2; i < 6; i++) {
            g_rect((f32)i * 42.0f + off, y, 36.0f, 24.0f, 0.26f);
            g_rect((f32)i * 42.0f + off, y, 36.0f, 2.0f, 0.72f);
        }
    }
}

static APART void sc_hurt(f32 t)                 /* a root ring and a tritone ring (x1.414) over grain */
{
    int i, q = (int)(t * 8.0f);
    f32 pu = 1.0f + 0.1f * hop;
    g_ring(78.0f, 118.0f, 30.0f * pu, 2.0f, 0.78f);
    g_ring(78.0f, 118.0f, 30.0f * pu + 8.0f, 1.2f, 0.4f);
    g_ring(162.0f, 118.0f, 42.4f * pu, 2.0f, 0.78f);
    for (i = 0; i < 12; i++)
        g_rect(20.0f + 200.0f * hf((uint32_t)(q * 13 + i)), 96.0f + 44.0f * hf((uint32_t)(q * 7 + i + 99)), 2.5f, 2.5f, 0.55f);
}

static APART void bran(f32 x, f32 y, f32 an, f32 len, int dp, uint32_t h)   /* a branch that splits in two, each shorter */
{
    f32 l = len * sat(grow * 6.0f - (f32)dp), x1 = x + l * cos_turns(an), y1 = y + l * sin_turns(an);
    if (l <= 0.0f) return;
    g_line(x, y, x1, y1, 3.0f - 0.45f * (f32)dp, 0.75f);
    if (dp < 5) {
        bran(x1, y1, an - 0.06f - 0.05f * hf(h), len * 0.76f, dp + 1, h * 2u + 1u);
        bran(x1, y1, an + 0.06f + 0.05f * hf(h + 7u), len * 0.76f, dp + 1, h * 2u + 2u);
    }
}

static APART void sc_fract(f32 t)                /* growth that restarts a little with each note, and dust falling in steps */
{
    int i, q = (int)(t * 10.0f);
    bran(120.0f, 204.0f, -0.25f, 38.0f, 0, 1u);
    for (i = 0; i < 10; i++)
        g_disc(20.0f + 200.0f * hf((uint32_t)i), 20.0f + 190.0f * fractf((f32)q * 0.007f + 0.37f * (f32)i), 1.2f, 0.5f);
}

static APART void sc_vhs(f32 t)                  /* two tracking bars, each a shifted edge and a handful of static blocks */
{
    int b, k, q = (int)(t * 8.0f);
    for (b = 0; b < 2; b++) {
        f32 y = 30.0f + 170.0f * fractf((f32)q * 0.0085f + 0.45f * (f32)b), sh = 14.0f * hf((uint32_t)(q * 2 + b));
        g_rect(0.0f, y, 240.0f, 8.0f, 0.15f);
        g_line(sh, y, 240.0f, y, 1.5f, 0.72f);
        for (k = 0; k < 12; k++)
            g_rect(224.0f * hf((uint32_t)(q * 31 + k * 3 + b)), y + 9.0f * hf((uint32_t)(q * 17 + k + b * 5)), 4.0f + 14.0f * hf((uint32_t)(k + q)), 1.5f, 0.6f);
    }
}

static APART void sc_matrix(f32 t)               /* 14 x 8 cells of 0 and 1: more show as heat rises; four flip at a time */
{
    int i, q = (int)(t * 8.0f);
    f32 hq = (f32)(int)(heat * 4.0f) * 0.25f + 0.08f;
    if ((uint32_t)q != hq_n) { hq_n = (uint32_t)q; for (i = 0; i < 4; i++) salt[hs((uint32_t)(q * 4 + i)) % 112u]++; }
    for (i = 0; i < 112; i++)
        if (hf((uint32_t)(i * 3 + 1)) < hq) {
            f32 x = 22.0f + (f32)(i % 14) * 15.5f, y = 42.0f + (f32)(i / 14) * 21.0f, a = 0.72f + 0.25f * hq;
            if (hs((uint32_t)i * 9u + salt[i]) & 1u) g_rect(x - 1.0f, y - 6.0f, 2.5f, 12.0f, a);
            else g_ring(x, y, 4.5f, 1.4f, a);
        }
}

static APART void sc_steps(f32 bt)               /* a 16-step row with its playhead, the arp's four dots and the kick's ring */
{
    int i, stp = (int)(bt * 4.0f) + 4 * (beatn & 3), kq = (int)((1.0f - bt) * 4.0f);
    for (i = 0; i < 16; i++) g_rect(16.0f + (f32)i * 13.5f, 112.0f, 10.0f, 10.0f, i == stp ? 0.95f : (i & 3) == 0 ? 0.72f : 0.3f);
    for (i = 0; i < 4; i++) g_disc(84.0f + (f32)i * 24.0f, 150.0f - (f32)ARP[i] * 2.0f, 4.0f, i == (stp & 3) ? 0.9f : 0.35f);
    g_ring(120.0f, 76.0f, 10.0f + 6.0f * (f32)kq, 2.0f, 0.8f);
}

static SMALL void s_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, l, j;
    f32 t = vis->t, dt = vis->dt, fade = 0.3f + 0.7f * (f32)(int)(absf(2.0f * vis->algo_t - 1.0f) * 3.0f) * (1.0f / 3.0f), ys;

    if (vis->notes != seen_n) {
        seen_n = vis->notes; hop_t = 1.0f; heat = minf(1.0f, heat + 0.3f); grow = maxf(0.0f, grow - 0.4f);
        for (l = 0; l < 3; l++) oxt[l] = ((f32)((int)vis->last_pitch % 12) - 5.5f) * (f32)(l + 1);
    }
    if (vis->beat < pbeat - 0.5f) beatn++;
    pbeat = vis->beat;
    hop_t = maxf(0.0f, hop_t - dt * 2.5f);
    hop = (f32)(int)(hop_t * 4.0f + 0.99f) * 0.25f;
    heat = maxf(0.0f, heat - dt * 0.05f);
    grow = minf(1.0f, grow + dt * 0.4f);
    for (l = 0; l < 3; l++) {
        oxs[l] += (oxt[l] - oxs[l]) * minf(1.0f, dt * 3.0f);
        for (j = 0; j < 12; j++) glow[l][j] = maxf(0.0f, glow[l][j] - dt * 1.2f);
    }
    for (j = 0; j < NVOICE; j++)
        if (vis->v[j].on) {
            int nn = vis->v[j].note, ly = imin(imax((nn - 40) / 12, 0), 2);
            glow[ly][nn % 12] = maxf(glow[ly][nn % 12], 0.3f + 0.7f * sat(vis->v[j].env));
        }
    ys = 30.0f + 176.0f * fractf((f32)(int)(t * 12.0f) * (1.0f / 60.0f));

    g_dim(fade);
    switch (algo) {
    case 0: sc_film(t); break;
    case 1: sc_crack(vis->notes); break;
    case 2: sc_tiles(t); break;
    case 3: sc_hurt(t); break;
    case 4: sc_fract(t); break;
    case 5: sc_vhs(t); break;
    case 6: sc_matrix(t); break;
    default: sc_steps(vis->beat); break;
    }
    leds(ys);
    g_rect(14.0f, ys - 5.0f, 212.0f, 5.0f, 0.1f);
    g_line(14.0f, ys, 226.0f, ys, 1.4f, 0.85f);
    g_dim(1.0f);
}

const InstDef inst_spiral = {
    "SPIRAL",
    {255, 100, 20},
    {"CUTOFF", "GRIT", "CRUSH", "SQUASH"},
    {"CLOSER", "SPIRAL", "VECTOR", "HURT", "FRAGILE", "GHOSTS", "ZERO", "INMOTN"},
    {{35, 30, 50, 10}, 0, {12, 50, 85, 40}, {0, 55, 0, 0}, {22, 4, 30, 55}, {0, 3, 1, 60}, {0, 0, 0}},
    0.28f,
    s_block, s_note, s_render, 0, s_draw,
};
