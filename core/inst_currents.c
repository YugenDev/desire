/* CURRENTS: Tame Impala (Kevin Parker), one rebuilt sound and one scene per algorithm. Every reference is from
 * the research notes (ti.md); V = Parker or his engineer said it, S = press or Wikipedia, W = weak, MINE = my own
 * build where the sources give no settings. Pictures are generic shapes: no cover art, no likeness, no logo.
 *
 *   K1 CUTOFF  the filter, formants or resonance (x0.5 .. x2) of the algorithm
 *   K2 PHASER  a four-stage phaser on every algorithm: depth and feedback ("an automated flanger on the whole
 *              mix", SOS V; Electro-Harmonix Small Stone, Premier Guitar S). The sweep is shared by all voices.
 *   K3 TAPE    tape: wow and flutter on the pitch plus saturation (drums bounced to Revox B77 / Ampex ATR-700
 *              and kept, SOS V)
 *   K4 DRIVE   distortion, resonance or bit crunch, as each algorithm has it
 *
 * LETIT    "Let It Happen" (Currents): Juno-106 saw + sub + chorus pad (SOS node 4921408 V; Wikipedia S). Its
 *          second half "repeats like a scratched disc" (Wikipedia S): a slice of the pad, loops of 0.11 s.
 *          The slice length and the odds are MINE.
 * LESSI    "The Less I Know the Better": the bass is a P-Bass preset of a Roland GR-55 guitar synth, pitched down
 *          an octave and driven (Wikipedia, Premier Guitar, Mixdown S); '80s synth-disco: eighth-note octaves.
 * PROONE   Sequential Pro One, "probably my favourite monosynth" (SOS V), leads "crying in outer space" (MusicRadar
 *          V): two oscillators, B hard-synced and swept, a 24 dB low-pass, glide. The sweep is MINE.
 * D50      Roland D-50 and JV-1080, central to Currents (SOS V): a PCM chiff, an FM bell, a formant choir; DRIVE
 *          lowers the bit depth. The ratios are MINE.
 * SLOWRSH  Roland SH-101 on The Slow Rush, bass included, "a better synth than the Minimoog" (SOS V): saw, PWM
 *          pulse, sub square, 24 dB low-pass. Settings MINE.
 * BORDER   "Borderline": "make any kick drum sound like an 808 by making the EQ resonate" (SOS V): a sine kick
 *          through a narrow resonant peak near 60 Hz (CUTOFF moves it); the keys tune the body. Settings MINE.
 * LONER    Lonerism / Innerspeaker drums: a dbx 165 "my favourite compressor", crunchy and squashed (SOS V), a
 *          1960s Ludwig kit, then tape (SOS V). Keys: kick, snare, hat by pitch. The squash is a feed-back gain
 *          that lifts the tail; its numbers are MINE.
 * ELEPHNT  "Elephant": a guitar played as a synth, "tricking people into thinking a guitar is actually a synth"
 *          (Parker, via Wikipedia S), into a fuzz and an Electro-Harmonix Small Stone phaser (Premier Guitar S).
 *          Here the phaser leans on more feedback and sweeps slower. The octave-up fuzz is MINE.
 * DEADBT   "Deadbeat" (2025): a TR-808 through a guitar amp, a Vermona DRM1 as room sound (W). A long sine boom
 *          into a driven amp and a speaker low-pass, a noise room that follows the hit. Settings MINE.
 *
 * Pictures (ti.md visual list): Currents cover (Robert Beatty), a silver sphere in turbulent flow, vortex
 * shedding, op-art (Far Out S): flow lines bent round the sphere. They stay still between notes and step on a
 * note. The sphere carries the live "big green blob" oscilloscope (Pollstar S) as an XY Lissajous trace
 * whose ratio is the newest note. LETIT: a swirling sky (the video S). LESSI: hand-drawn line wobble (the video S).
 * PROONE: the hovering ring of lights like a UFO (Pollstar, Miami New Times S). D50: a landscape recursing into
 * itself (Innerspeaker cover S; pairing MINE). SLOWRSH: a sand-filled room doorway (Kolmanskop, Neil Krug S).
 * BORDER: shock rings (MINE). LONER: a fence in front of a garden, a light-leak corner (Lonerism cover S).
 * ELEPHNT: cycling bands (the video S). DEADBT: confetti ("Lost in Yesterday", live S).
 *
 * Where the keys play drums (BORDER, LONER, DEADBT) the scene also carries the pieces being played (MINE,
 * generic shapes): a kick whose beater hits a head that booms and ripples, a snare struck by a stick with its
 * wires rattling, two hats that chick shut and glint. The sphere moves up to make room.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[NALGO] = {0.95f, 0.72f, 0.83f, 1.8f, 0.72f, 0.75f, 2.6f, 0.78f, 0.7f};
static const f32 ZL[3] = {0.63f, 0.9f, 2.0f};   /* LONER: the kick, snare and hat were 16 dB apart; now within about 5 */
#define ADV(p, inc) do { (p) += (inc); (p) -= (f32)(int)(p); } while (0)
#define DK(t) exp2fx(-1.4427f * isr / (t))

static void d_block(const Blk *b) { (void)b; }

static void d_note(Voice *v, const Blk *b)
{
    int i;
    if (!v->u[0]) v->u[0] = 0x7A3E1105u + v->idx * 2767u;
    if (v->env < 0.001f) {
        for (i = 0; i < 14; i++) v->s[i] = 0.0f;
        for (i = 0; i < 4; i++) v->r[0].w[i] = 0.0f;
        v->r[1].w[0] = 0.0f;
        for (i = 0; i < 6; i++) v->ph[i] = i == 1 ? v->r1 : i == 2 ? v->r2 : 0.0f;
    }
    v->s[4] = v->s[9] = v->s[10] = 0.0f;         /* time since the note, the aux counter, the repeat count */
    v->s[5] = v->s[6] = v->s[7] = 1.0f;          /* every note is a new hit */
    if (b->algo == 5 || b->algo == 6 || b->algo == 8) v->ph[5] = 0.0f;
}

static void d_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i, zn = ((int)v->note + 7) % 12 / 4;       /* LONER: 0 kick, 1 snare, 2 hat */
    f32 isr = b->isr, cm = exp2fx(2.0f * b->k[0] - 1.0f), pm = b->k[1], tp = b->k[2], dr = b->k[3], nrm = LEVEL[algo] * (algo == 6 ? ZL[zn] : 1.0f);
    f32 pitch = v->pitch + b->bend + 0.22f * tp * (tsin(b->time * 0.55f + v->r1) + 0.35f * tsin(b->time * 6.1f + v->r2));
    f32 lfo = tsin(b->time * 0.6f), sw = 0.5f + 0.5f * tsin(b->time * (algo == 7 ? 0.18f : 0.31f));
    f32 d = minf(mtof(pitch) * isr, 0.3f), fk = clampf(mtof(pitch - 24.0f), 36.0f, 110.0f);
    f32 tf = tanfx(H1_PI * 300.0f * exp2fx(3.2f * sw) * isr), ac = (tf - 1.0f) / (tf + 1.0f);
    f32 fb = (algo == 7 ? 0.8f : 0.45f) * pm, mx = 0.5f * pm, tg = 1.0f + 3.0f * tp, itg = 1.0f / (1.0f + 1.2f * tp);
    f32 pa = v->ph[0], pb = v->ph[1], pc = v->ph[2], pd = v->ph[3], pe = v->ph[4], pf = v->ph[5];
    f32 ta = v->s[4], e1 = v->s[5], e2 = v->s[6], e3 = v->s[7], gl = v->s[8], ax = v->s[9], rp = v->s[10];
    f32 d1 = 0.999f, d2 = 0.999f, d3 = 0.999f, g1 = d, g2 = 0.0f, g3 = 0.0f, rate = 0.0f;
    f32 *apx = v->r[0].w, lz = v->r[1].w[0], gs = v->s[11];
    Svf sa, sb;

    switch (algo) {
    case 0:                                      /* LETIT */
        g1 = d * (1.0f + 0.006f * lfo); g2 = d * (1.0f - 0.006f * lfo); d2 = DK(0.07f);
        svf_set(&sa, 1300.0f * cm, 0.9f, isr);
        break;
    case 1:                                      /* LESSI */
        rate = clampf(b->bpm, 40.0f, 240.0f) * (1.0f / 30.0f) * isr; d1 = DK(0.28f); d2 = DK(0.16f);
        svf_set(&sa, 380.0f * cm * (1.0f + 2.5f * e2), 1.2f, isr);
        break;
    case 2:                                      /* PROONE */
        if (ta == 0.0f) gl = pitch - 2.0f;
        gl += (pitch - gl) * (1.0f - exp2fx(-(f32)n * isr * 16.0f));
        g1 = minf(mtof(gl + 0.2f * sat((ta - 0.25f) * 2.0f) * tsin(ta * 5.5f)) * isr, 0.25f); d2 = DK(0.5f);
        svf_set(&sa, 1000.0f * cm * (1.0f + 3.0f * e2), 1.8f, isr); sb = sa;
        break;
    case 3:                                      /* D50 */
        d1 = DK(1.3f); d2 = DK(0.45f); d3 = DK(0.02f); g1 = minf(d * 2.0f, 0.3f); g2 = 1.0f + 1.5f * cm;
        g3 = 6.0f + 120.0f * (1.0f - dr) * (1.0f - dr);
        svf_set(&sa, 800.0f * cm, 7.0f, isr); svf_set(&sb, 1150.0f * cm, 7.0f, isr);
        break;
    case 4:                                      /* SLOWRSH */
        g1 = zn == 0 ? d * 0.5f : d; d2 = DK(0.35f);
        svf_set(&sa, 330.0f * cm * (1.0f + 5.0f * e2), 2.4f, isr); sb = sa;
        break;
    case 5:                                      /* BORDER */
        d1 = DK(0.4f); d2 = DK(0.05f); d3 = DK(0.007f);
        svf_set(&sa, 60.0f * cm, 14.0f, isr);
        break;
    case 6:                                      /* LONER */
        d1 = DK(zn == 0 ? 0.3f : zn == 1 ? 0.17f : 0.05f); d2 = DK(zn == 1 ? 0.06f : 0.04f); d3 = DK(0.008f);
        svf_set(&sa, (zn == 0 ? 700.0f : zn == 1 ? 1700.0f : 5500.0f) * cm, zn == 1 ? 1.4f : 0.8f, isr);
        break;
    case 7:                                      /* ELEPHNT */
        d1 = DK(1.6f); d2 = DK(0.4f); g2 = d * 1.003f;
        svf_set(&sa, 2200.0f * cm * (1.0f + 1.5f * e2), 1.1f, isr);
        break;
    default:                                     /* DEADBT */
        d1 = DK(1.1f); d2 = DK(0.06f); d3 = DK(0.5f);
        svf_set(&sa, 3200.0f * cm, 0.8f, isr); svf_set(&sb, 700.0f, 1.0f, isr);
        break;
    }

    for (i = 0; i < n; i++) {
        f32 nz = noise_s(&v->u[0]), y = 0.0f, x, lo, bp, lo2, bp2, z;
        int k;
        ta += isr;
        switch (algo) {
        case 0:                                  /* a Juno pad that now and then loops a slice of itself */
            ax += isr;
            if (rp <= 0.0f) {
                if (ax >= 0.45f) {
                    ax = 0.0f;
                    if (ta > 0.8f && rng_f(&v->u[0]) < 0.4f) { rp = 3.0f + (f32)(int)(rng_f(&v->u[0]) * 4.0f); pd = pa; pe = pb; }
                }
            } else if (ax >= 0.11f) { ax = 0.0f; pa = pd; pb = pe; e2 = 1.0f; rp -= 1.0f; }
            x = saw_bl(pa, g1) + saw_bl(pb, g2) + 0.8f * pulse_bl(pc, d * 0.5f, 0.5f);
            SVF_TICK(sa, &v->s[0], softclip(x * (0.5f + 3.0f * dr)), lo, bp);
            y = lo * sat(ta * 2.5f) * (rp > 0.0f ? 0.4f + 0.6f * e2 : 1.0f);
            ADV(pa, g1); ADV(pb, g2); ADV(pc, d * 0.5f);
            e2 *= d2;
            break;
        case 1:                                  /* a driven P-Bass preset an octave down, eighth-note octaves */
            ax += rate;
            if (ax >= 1.0f) { ax -= 1.0f; rp = 1.0f - rp; e1 = e2 = 1.0f; }
            g1 = rp > 0.5f ? d : d * 0.5f;
            SVF_TICK(sa, &v->s[0], 0.55f * pulse_bl(pa, g1, 0.38f) + tsin(pa) + 0.4f * tsin(pa * 2.0f), lo, bp);
            gs += (0.15f + 0.85f * e1 - gs) * 0.02f;     /* the octave accents ramp in over about a millisecond, not a step */
            y = softclip(lo * (1.5f + 9.0f * dr)) * gs;
            ADV(pa, g1);
            e1 *= d1; e2 *= d2;
            break;
        case 2:                                  /* a Pro One: osc B hard-synced to A and swept, two poles */
            pa += g1;
            if (pa >= 1.0f) { pa -= 1.0f; pb = 0.0f; }
            pb += g1 * (1.0f + 1.6f * e2); pb -= (f32)(int)pb;
            x = softclip((0.6f * saw_bl(pa, g1) + 0.5f * (2.0f * pb - 1.0f)) * (1.0f + 5.0f * dr));
            SVF_TICK(sa, &v->s[0], x, lo, bp);
            SVF_TICK(sb, &v->s[2], lo, lo2, bp2);
            y = lo2 * 1.4f;
            e2 *= d2;
            break;
        case 3:                                  /* a D-50: PCM chiff, FM bell, formant choir, few bits */
            x = tsin(pc + g2 * e2 * tsin(pd)) * e1;
            z = saw_bl(pa, d) + 0.8f * saw_bl(pb, d * 1.004f);
            SVF_TICK(sa, &v->s[0], z, lo, bp);
            SVF_TICK(sb, &v->s[2], z, lo2, bp2);
            y = x * 0.5f + (bp + 0.7f * bp2) * 0.3f * sat(ta * 1.2f) + nz * e3 * 0.2f;
            y = (f32)ifloor(y * g3 + 0.5f) / g3;
            ADV(pa, d); ADV(pb, d * 1.004f); ADV(pc, g1); ADV(pd, g1 * 3.5f);
            e1 *= d1; e2 *= d2; e3 *= d3;
            break;
        case 4:                                  /* an SH-101: saw, PWM pulse, sub square, two poles */
            x = 0.8f * saw_bl(pa, g1) + 0.55f * pulse_bl(pb, g1, 0.5f + 0.35f * tsin(ta * 0.7f)) + 0.7f * pulse_bl(pc, g1 * 0.5f, 0.5f) + nz * 0.02f;
            SVF_TICK(sa, &v->s[0], x, lo, bp);
            SVF_TICK(sb, &v->s[2], lo, lo2, bp2);
            y = softclip(lo2 * (1.2f + 8.0f * dr)) * 1.1f;
            ADV(pa, g1); ADV(pb, g1); ADV(pc, g1 * 0.5f);
            e2 *= d2;
            break;
        case 5:                                  /* a sine kick into a narrow resonant peak */
            x = tsin(pf) * e1 + nz * e3 * 0.6f;
            SVF_TICK(sa, &v->s[0], x, lo, bp);
            y = softclip((x * 0.8f + bp * 1.2f) * (1.0f + 5.0f * dr));
            ADV(pf, fk * (1.0f + 2.5f * e2) * isr);
            e1 *= d1; e2 *= d2; e3 *= d3;
            break;
        case 6:                                  /* kick, snare or hat, squashed by a feed-back gain, crunched */
            x = zn == 0 ? tsin(pf) * e1 + nz * e3 * 0.5f : nz;
            SVF_TICK(sa, &v->s[0], x, lo, bp);
            y = zn == 0 ? lo : zn == 1 ? bp * e1 * 1.4f + tsin(pf) * e2 * 0.5f : (nz - lo) * e1 * 0.5f;
            y = softclip(y / (0.25f + 3.0f * ax) * (0.8f + 3.0f * dr));
            ax += (absf(y) - ax) * (absf(y) > ax ? 0.05f : 0.0006f);
            ADV(pf, (zn == 0 ? 55.0f * (1.0f + 2.5f * e2) : 190.0f * (1.0f + 0.4f * e2)) * isr);
            e1 *= d1; e2 *= d2; e3 *= d3;
            break;
        case 7:                                  /* a guitar played as a synth: fuzz, an octave up */
            SVF_TICK(sa, &v->s[0], saw_bl(pa, d) + 0.8f * saw_bl(pb, g2), lo, bp);
            x = softclip(lo * (0.4f + 0.6f * e1) * (3.0f + 30.0f * dr));
            ax += (absf(x) - ax) * 0.002f;
            y = x * 0.8f + 0.5f * (absf(x) - ax);
            ADV(pa, d); ADV(pb, g2);
            e1 *= d1; e2 *= d2;
            break;
        default:                                 /* an 808 boom through a guitar amp, and a noise room */
            x = tsin(pf) * e1 + nz * e2 * e2 * e2 * e2 * 0.4f;
            SVF_TICK(sa, &v->s[0], softclip(x * (2.0f + 18.0f * dr)), lo, bp);
            SVF_TICK(sb, &v->s[2], nz, lo2, bp2);
            y = lo * 0.7f + bp2 * e3 * e1 * 0.5f;
            ADV(pf, fk * (1.0f + 4.0f * e2) * isr);
            e1 *= d1; e2 *= d2; e3 *= d3;
            break;
        }
        y = softclip(y * tg) * itg;              /* tape */
        z = y + fb * lz;                       /* the phaser: four all-passes, one shared sweep */
        for (k = 0; k < 4; k++) { f32 w = ac * z + apx[k]; apx[k] = z - ac * w; z = w; }
        lz = z;
        out[i] = (y + mx * (z - y)) * nrm;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pc; v->ph[3] = pd; v->ph[4] = pe; v->ph[5] = pf;
    v->s[4] = ta; v->s[5] = e1; v->s[6] = e2; v->s[7] = e3; v->s[8] = gl; v->s[9] = ax; v->s[10] = rp;
    v->r[1].w[0] = lz;
    v->s[11] = gs;
}

/* ---- picture: the sphere in its flow, one ink. The flow stays still between notes; the trace is the small thing that moves ---- */
static f32 lev_s, hop, hop_t;
static uint32_t seen_n;

static APART void flow(f32 ph, int nl, f32 a)    /* streamlines bent round the sphere, a wake behind it (vortex shedding) */
{
    int i, j;
    f32 p[26];
    for (i = 0; i < nl; i++) {
        f32 y0 = 28.0f + (f32)i * (152.0f / (f32)(nl - 1)), dyc = y0 - 104.0f, hw = sqrtfx(10000.0f - dyc * dyc);
        for (j = 0; j < 11; j++) {
            f32 x = 120.0f - hw + (f32)j * hw * 0.2f, dx = x - 120.0f, r2 = dx * dx + dyc * dyc + 60.0f;
            p[2 * j] = x;
            p[2 * j + 1] = y0 + dyc * minf(1600.0f / r2, 1.2f)
                           + 7.0f * sat((dx - 30.0f) * 0.02f) * (1.0f - sat(absf(dyc) * 0.012f)) * tsin(dx * 0.019f - ph + (f32)(i & 1) * 0.5f);
        }
        g_poly(p, 11, 0, 1.3f, a);
    }
}

static APART void orb(f32 cx, f32 cy, f32 r, f32 lev, f32 t, f32 np)   /* the silver sphere and its oscilloscope trace */
{
    int i, na = 2 + (int)np % 3;
    f32 p[60], amp = (0.35f + 0.65f * lev) * (r - 8.0f), rot = (f32)(int)(t * 10.0f) * 0.035f;
    g_mode(G_PAINT); g_disc(cx, cy, r + 4.0f, 0.0f); g_disc(cx, cy, r, 0.72f); g_disc(cx, cy, r - 5.0f, 0.22f); g_mode(G_MAX);
    g_ring(cx, cy, r, 2.4f, 0.95f); g_arc(cx, cy, r - 2.0f, 0.55f, 0.72f, 2.0f, 1.0f);
    for (i = 0; i < 30; i++) {
        f32 u = (f32)i * (1.0f / 30.0f);
        p[2 * i] = cx + amp * tsin(u * (f32)na + rot);
        p[2 * i + 1] = cy + amp * tsin(u * 3.0f);
    }
    g_poly(p, 30, 1, 5.0f, 0.4f);
    g_poly(p, 30, 1, 2.4f, 1.0f);
}

static APART void sc_letit(f32 t)                /* a swirling sky: spiral arms turning about the sphere, in steps */
{
    int i;
    f32 rot = (f32)(int)(t * 3.0f) * 0.045f;
    for (i = 0; i < 5; i++) g_arc(120.0f, 104.0f, 50.0f + (f32)i * 10.0f, rot + (f32)i * 0.17f, rot + (f32)i * 0.17f + 0.3f, 2.4f, 0.78f);
}

static APART void sc_lessi(f32 t)                /* hand-drawn wobble: rings round the sphere, redrawn at 5 Hz */
{
    int i, s = (int)(t * 5.0f);
    for (i = 0; i < 2; i++)
        g_ring(120.0f + (f32)((s * (i + 3) * 7) % 5 - 2), 104.0f + (f32)((s * (i + 5) * 3) % 5 - 2), 52.0f + (f32)i * 16.0f, 1.6f, 0.75f);
}

static APART void sc_proone(f32 t)               /* a ring of lights hovering below the sphere, beams up from it */
{
    int i;
    f32 rot = (f32)(int)(t * 3.0f) * (1.0f / 36.0f);
    g_ellipse(120.0f, 170.0f, 80.0f, 18.0f, 2.0f, 0.75f);
    for (i = 0; i < 10; i++) {
        f32 a = (f32)i / 10.0f + rot, x = 120.0f + 80.0f * tsin(a + 0.25f), y = 170.0f + 18.0f * tsin(a);
        g_beam(x, y, 120.0f + (x - 120.0f) * 1.1f, 140.0f - 100.0f * (1.0f - absf(x - 120.0f) / 80.0f * 0.5f), 4.0f, 1.0f, 0.5f, 0.0f, 1.0f);
        g_disc(x, y, 3.5f, 1.0f);
    }
}

static APART void sc_d50(void)                   /* a ridge line that recurses into itself (Droste) */
{
    int i, j;
    static const f32 R[14] = {30.0f, 180.0f, 56.0f, 150.0f, 92.0f, 172.0f, 130.0f, 124.0f, 160.0f, 164.0f, 190.0f, 136.0f, 212.0f, 176.0f};
    f32 p[14], s = 1.0f;
    for (i = 0; i < 5; i++) {
        for (j = 0; j < 7; j++) { p[2 * j] = 120.0f + (R[2 * j] - 120.0f) * s; p[2 * j + 1] = 112.0f + (R[2 * j + 1] - 112.0f) * s; }
        g_poly(p, 7, 0, 2.4f, 0.95f - 0.04f * (f32)i);
        s *= 0.6f;
    }
}

static APART void sc_slowrsh(f32 t)              /* a room doorway with the sand pouring in, a dune on the floor */
{
    int i;
    g_poly((const f32[]){56.0f, 214.0f, 56.0f, 60.0f, 88.0f, 28.0f, 152.0f, 28.0f, 184.0f, 60.0f, 184.0f, 214.0f}, 6, 0, 4.0f, 0.9f);
    g_line(120.0f, 30.0f, 120.0f, 150.0f, 1.6f, 0.4f);
    for (i = 0; i < 6; i++) g_disc(120.0f + (f32)((i * 5) % 7 - 3), 36.0f + fractf((f32)(int)(t * 6.0f) * 0.133f + (f32)i * 0.17f) * 112.0f, 1.8f, 0.9f);
    g_fill((const f32[]){60.0f, 214.0f, 90.0f, 176.0f, 120.0f, 148.0f, 150.0f, 176.0f, 180.0f, 214.0f}, 5, 0.7f);
    g_line(40.0f, 214.0f, 200.0f, 214.0f, 2.0f, 0.5f);
}

static APART void sc_loner(f32 hp)               /* a fence in front of a garden, a light-leak corner */
{
    int i;
    g_glow(188.0f, 44.0f, 56.0f + 16.0f * hp, 0.7f);
    for (i = 0; i < 11; i++) {
        f32 x = 28.0f + (f32)i * 18.4f, hw = sqrtfx(9000.0f - (x - 120.0f) * (x - 120.0f));
        g_rect(x, 106.0f - hw, 5.0f, 2.0f * hw, 0.82f); g_disc(x + 2.5f, 106.0f - hw, 3.2f, 0.9f);
    }
    g_rect(36.0f, 70.0f, 168.0f, 4.0f, 0.8f); g_rect(40.0f, 150.0f, 160.0f, 4.0f, 0.8f);
}

static APART void sc_elephnt(f32 t)              /* colour bands cycling out from the sphere, in steps */
{
    int i;
    for (i = 0; i < 6; i++) g_ring(120.0f, 104.0f, 46.0f + (f32)((i * 8 + (int)(t * 3.0f) * 4) % 48), 5.0f, 0.72f);
}

static APART void sc_deadbt(f32 t)               /* confetti falling */
{
    int i;
    f32 tq = (f32)(int)(t * 6.0f) * (1.0f / 6.0f);
    for (i = 0; i < 16; i++) {
        f32 x = 24.0f + (f32)((i * 37) % 190) + 6.0f * tsin(tq * 0.3f + (f32)i * 0.21f), y = 8.0f + fractf((f32)i * 0.173f + tq * (0.05f + 0.012f * (f32)(i % 5))) * 200.0f;
        if ((x - 120.0f) * (x - 120.0f) + (y - 108.0f) * (y - 108.0f) < 10000.0f) g_rect(x, y, 5.0f, 3.0f, 0.75f + 0.05f * (f32)(i % 5));
    }
}

/* ---- the drum pieces of the algorithms whose keys play them: e runs 1 -> 0 from a hit, s is how hard ---- */
static struct { f32 e[3], s[3]; } dr;           /* 0 kick, 1 snare, 2 hat (LONER's zn) */
static uint32_t seen_serial[NVOICE];

static SMALL void drum_hits(const Vis *vis, int algo)
{
    static const f32 FALL[3] = {2.5f, 3.5f, 3.0f};
    int i, z;
    for (z = 0; z < 3; z++) {
        if (vis->fresh) dr.e[z] = 0.0f;
        dr.e[z] = maxf(0.0f, dr.e[z] - vis->dt * FALL[z]);
    }
    for (i = 0; i < NVOICE; i++) {
        f32 s;
        if (vis->v[i].serial == seen_serial[i]) continue;
        seen_serial[i] = vis->v[i].serial;
        if (vis->fresh || !vis->v[i].on || (algo != 5 && algo != 6 && algo != 8)) continue;
        z = algo == 6 ? ((int)vis->v[i].note + 7) % 12 / 4 : 0;
        s = 0.4f + 0.6f * (f32)vis->v[i].vel * (1.0f / 127.0f);
        dr.s[z] = dr.e[z] > 0.6f ? maxf(dr.s[z], s) : s;       /* a chord: the hardest of them */
        dr.e[z] = 1.0f;
    }
}

static f32 stepq(f32 e) { return (f32)(int)(e * 4.0f + 0.99f) * 0.25f; }   /* in steps: fewer pixels change */

static APART void kick(f32 cx, f32 cy, f32 r)    /* front on: the beater strikes the head, the head booms */
{
    int i;
    f32 q = stepq(dr.e[0]), b = q * dr.s[0], R = r + 0.12f * r * b, bx = cx + 0.55f * r * (1.0f - q), by = cy + 0.65f * r * (1.0f - q);
    g_mode(G_PAINT); g_disc(cx, cy, R + 3.0f, 0.0f); g_disc(cx, cy, R, 0.16f + 0.3f * b); g_mode(G_MAX);
    g_ring(cx, cy, R, 4.0f, 0.95f);
    g_ring(cx, cy, r - 7.0f, 1.4f, 0.55f);
    for (i = 0; i < 6; i++) g_disc(cx + R * tsin((f32)i / 6.0f + 0.25f), cy + R * tsin((f32)i / 6.0f), 3.2f, 1.0f);
    if (q > 0.0f)
        for (i = 0; i < 2; i++) g_ring(cx, cy, r * (0.28f + 0.3f * (f32)i + 0.22f * (1.0f - q)), 1.6f + 2.0f * b, (0.9f - 0.2f * (f32)i) * b);
    g_line(cx, cy + r + 12.0f, bx, by, 3.0f, 0.7f);
    g_line(cx - 12.0f, cy + r + 12.0f, cx + 12.0f, cy + r + 12.0f, 5.0f, 0.8f);       /* the pedal */
    g_disc(bx, by, 0.17f * r + 1.0f, 1.0f);
}

static APART void snare(f32 cx, f32 cy, f32 t)   /* the head flexes under the stick, the wires rattle below */
{
    int i;
    f32 q = stepq(dr.e[1]), b = q * dr.s[1], dip = 9.0f * b, j = ((int)(t * 30.0f) & 1 ? 3.0f : -3.0f) * b;
    f32 p[18];
    g_mode(G_PAINT); g_rect(cx - 31.0f, cy - 4.0f, 62.0f, 36.0f, 0.0f); g_rect(cx - 28.0f, cy, 56.0f, 22.0f, 0.14f + 0.3f * b); g_mode(G_MAX);
    g_line(cx - 28.0f, cy, cx - 28.0f, cy + 22.0f, 3.0f, 0.9f); g_line(cx + 28.0f, cy, cx + 28.0f, cy + 22.0f, 3.0f, 0.9f);
    g_line(cx - 28.0f, cy + 22.0f, cx + 28.0f, cy + 22.0f, 3.0f, 0.9f);
    for (i = -1; i <= 1; i++) g_line(cx + 17.0f * (f32)i, cy + 5.0f, cx + 17.0f * (f32)i, cy + 17.0f, 2.0f, 0.6f);
    p[0] = cx - 29.0f; p[1] = cy; p[2] = cx; p[3] = cy + dip; p[4] = cx + 29.0f; p[5] = cy;
    g_poly(p, 3, 0, 3.0f, 1.0f);                                                       /* the head */
    for (i = 0; i < 9; i++) { p[2 * i] = cx - 24.0f + 6.0f * (f32)i; p[2 * i + 1] = cy + 28.0f + ((i & 1) ? 2.0f + j : -2.0f - j); }
    g_poly(p, 9, 0, 1.4f, 0.6f + 0.4f * b);                                            /* the wires */
    g_line(cx - 30.0f, cy - 34.0f + 22.0f * q, cx - 1.0f, cy - 24.0f + (24.0f + dip) * q, 3.5f, 0.95f);
    g_disc(cx - 1.0f, cy - 24.0f + (24.0f + dip) * q, 3.5f, 1.0f);
    if (q > 0.5f)
        for (i = 0; i < 3; i++) {
            f32 a = 0.62f + 0.11f * (f32)i + 0.04f, u = tsin(a + 0.25f), v = tsin(a);
            g_line(cx + 8.0f + 9.0f * u, cy + 9.0f * v, cx + 8.0f + (13.0f + 12.0f * b) * u, cy + (13.0f + 12.0f * b) * v, 2.0f, 1.0f);
        }
}

static APART void hats(f32 cx, f32 cy)           /* two cymbals chick shut on their stand, and glint */
{
    int i;
    f32 q = stepq(dr.e[2]), b = q * dr.s[2], gap = 9.0f - 7.5f * q;
    g_mode(G_PAINT); g_rect(cx - 33.0f, cy - 19.0f, 66.0f, 38.0f, 0.0f); g_mode(G_MAX);
    g_line(cx, cy - 26.0f, cx, cy + 46.0f, 2.0f, 0.6f);
    g_line(cx, cy + 34.0f, cx - 15.0f, cy + 48.0f, 2.0f, 0.6f); g_line(cx, cy + 34.0f, cx + 15.0f, cy + 48.0f, 2.0f, 0.6f);
    for (i = -1; i <= 1; i += 2) {
        f32 y = cy + gap * (f32)i, k = (f32)i;
        g_fill((const f32[]){cx - 32.0f, y, cx - 9.0f, y + 7.0f * k, cx + 9.0f, y + 7.0f * k, cx + 32.0f, y}, 4, 0.6f + 0.4f * b);
    }
    g_disc(cx, cy - 26.0f, 3.0f, 0.9f);
    if (q > 0.0f) {                              /* the glint, a star at the rim */
        f32 l = 5.0f + 11.0f * b, x = cx + 26.0f, y = cy - 12.0f;
        g_line(x - l, y, x + l, y, 2.0f, 1.0f); g_line(x, y - l, x, y + l, 2.0f, 1.0f);
        g_line(cx - 40.0f, cy - 6.0f * b, cx - 36.0f, cy - 2.0f * b, 2.0f, b); g_line(cx - 40.0f, cy + 6.0f * b, cx - 36.0f, cy + 2.0f * b, 2.0f, b);
    }
}

static APART void peak(f32 k0)                   /* BORDER's EQ: a curve whose narrow peak follows CUTOFF and rings */
{
    f32 x = 90.0f + 60.0f * (f32)(int)(k0 * 16.0f) * (1.0f / 16.0f), h = 7.0f + 16.0f * stepq(dr.e[0]) * dr.s[0], p[14];
    p[0] = 56.0f; p[1] = 210.0f; p[2] = x - 16.0f; p[3] = 209.0f; p[4] = x - 5.0f; p[5] = 210.0f - h * 0.4f; p[6] = x; p[7] = 210.0f - h;
    p[8] = x + 5.0f; p[9] = 210.0f - h * 0.4f; p[10] = x + 16.0f; p[11] = 209.0f; p[12] = 184.0f; p[13] = 210.0f;
    g_poly(p, 7, 0, 2.4f, 0.9f);
}

/* the battery: the tide. The water at the foot of the picture stands as high as the charge; on USB power the
 * waves roll and a crest crosses them; on a low battery the water line blinks */
static APART void tide(const Vis *vis)
{
    f32 b = sat(vis->batt), k = batt_blink(vis), y = 235.0f - 19.0f * b, ph = 0.0f, p[34];
    int i;
    if (vis->batt < 0.0f) return;
    if (vis->batt_usb) ph = (f32)ifloor(vis->t * 6.0f) * (1.0f / 12.0f);
    for (i = 0; i < 17; i++) {
        p[2 * i] = 40.0f + 10.0f * (f32)i;
        p[2 * i + 1] = y + 2.5f * tsin((f32)i * 0.25f - ph);
    }
    if (y < 232.0f) g_rect(40.0f, y + 4.0f, 160.0f, 236.0f - y, 0.2f);
    g_poly(p, 17, 0, 2.0f, 0.85f * k);
    for (i = 0; i < 4; i++) g_line(32.0f, 235.0f - 19.0f * (f32)i * (1.0f / 3.0f), 36.0f, 235.0f - 19.0f * (f32)i * (1.0f / 3.0f), 1.0f, 0.45f);
    if (vis->batt_usb) {
        i = (int)(vis->t * 8.0f) % 15;
        g_poly(p + 2 * i, 3, 0, 3.5f, 1.0f);
    }
}

static SMALL void d_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo;
    f32 t = vis->t, dt = vis->dt, fade = 0.3f + 0.7f * (f32)(int)(absf(2.0f * vis->algo_t - 1.0f) * 3.0f) * (1.0f / 3.0f), lev, ph;

    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = (f32)(int)(sat(lev_s * 2.0f) * 4.0f) * 0.25f;
    if (vis->notes != seen_n) { seen_n = vis->notes; hop_t = 1.0f; }
    hop_t = maxf(0.0f, hop_t - dt * 2.5f);
    hop = (f32)(int)(hop_t * 4.0f + 0.99f) * 0.25f;
    ph = (f32)(vis->notes & 63u) * 0.37f;
    drum_hits(vis, algo);

    g_dim(fade);
    switch (algo) {
    case 0: flow(ph, 8, 0.72f); sc_letit(t); orb(120.0f, 104.0f, 40.0f, lev, t, vis->last_pitch); break;
    case 1: flow(ph, 9, 0.72f); sc_lessi(t); orb(120.0f, 104.0f, 40.0f, lev, t, vis->last_pitch); break;
    case 2: flow(ph, 6, 0.7f); sc_proone(t); orb(120.0f, 104.0f, 40.0f, lev, t, vis->last_pitch); break;
    case 3: sc_d50(); orb(120.0f, 112.0f, 24.0f, lev, t, vis->last_pitch); break;
    case 4: sc_slowrsh(t); orb(120.0f, 92.0f, 22.0f, lev, t, vis->last_pitch); break;
    case 5: {                                    /* a big 808 kick, its boom thrown out as rings, the peak below */
        f32 q = stepq(dr.e[0]);
        flow(ph, 8, 0.5f);
        if (q > 0.0f) g_ring(120.0f, 124.0f, 54.0f + 40.0f * (1.0f - q), 3.0f, q * dr.s[0]);
        kick(120.0f, 124.0f, 44.0f); peak(vis->k[0]);
        orb(120.0f, 46.0f, 22.0f, lev, t, vis->last_pitch);
        break;
    }
    case 6:
        flow(ph, 6, 0.35f);
        g_dim(fade * 0.5f); sc_loner(hop); g_dim(fade);
        kick(120.0f, 146.0f, 31.0f); snare(58.0f, 112.0f, t); hats(182.0f, 112.0f);
        orb(120.0f, 54.0f, 22.0f, lev, t, vis->last_pitch);
        break;
    case 7: flow(ph, 5, 0.7f); sc_elephnt(t); orb(120.0f, 104.0f, 40.0f, lev, t, vis->last_pitch); break;
    default:                                     /* the 808 boom out of a guitar amp's cabinet */
        flow(ph, 6, 0.4f); sc_deadbt(t);
        g_poly((const f32[]){58.0f, 76.0f, 182.0f, 76.0f, 182.0f, 196.0f, 58.0f, 196.0f}, 4, 1, 3.0f, 0.75f);
        g_line(58.0f, 90.0f, 182.0f, 90.0f, 2.0f, 0.6f);
        g_disc(74.0f, 83.0f, 3.0f, 0.9f); g_disc(88.0f, 83.0f, 3.0f, 0.9f); g_disc(102.0f, 83.0f, 3.0f, 0.9f);
        kick(120.0f, 134.0f, 36.0f);
        orb(120.0f, 46.0f, 22.0f, lev, t, vis->last_pitch);
        break;
    }
    g_dim(1.0f);
    tide(vis);
}

const InstDef inst_currents = {
    "UNDERTOW",
    {150, 80, 255},
    {"CUTOFF", "PHASER", "TAPE", "DRIVE"},
    {"YIELD", "ENVY", "PROONE", "D50", "TIDAL", "EDGE", "ALONE", "TUSK", "STOMP"},
    {{45, 55, 40, 30}, 0, {6, 60, 100, 78}, {0, 55, 0, 0}, {0, 3, 10, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    d_block, d_note, d_render, 0, d_draw,
};
