/* COMPUTER: Ninajirachi, "I Love My Computer" (2025). Every algorithm is a piece of the gear she is documented to use,
 * named after a track. Gear and confidence (research L21, T45):
 *   Ableton Live stock Wavetable, Operator and Simpler; FabFilter Pro-L 2; iPhone Voice Memos as a vocal mic and for
 *     sampling ("the gear behind I Love My Computer", MusicTech: search summary only, page not read)
 *   Ableton Wavetable, Auto Pan, Auto Filter and Xfer Serum on "F*ck My Computer" (Mix with the Masters: search summary)
 *   Sonic Charge Synplant as her softsynth pick (podcast show notes: inference)
 *   Universal Audio Apollo Twin (Equipboard citing a podcast: not emulated, it is an interface)
 *   "I can manipulate my own voice and make it sound like anything" (Bandcamp Daily, her words).
 * That these plugins made each track's sound is inference: the sources name the gear, not the patches. The picture is the
 * cover, her room: CRTs, cables, cartridges, keyboard, a cat on a monitor, a battery and a progress bar. A hidden thing is
 * ported from PIP's slot: eight notes rising, in a run, and one up. The ink is a CRT's cool blue-white glow.
 *
 *   IPOD     Operator: 3-op FM chain plus a ratio-2 carrier, sped-up bubble (the track name is inference)
 *   SING     Simpler: voice slices re-pitched per chop, two vowel formants jump per slice ("manipulate my voice")
 *   INFOHAZ  Wavetable: five-voice style unison saws morphing to a pulse as the table position scans, freefall dive
 *   CSIRAC   Serum: reese (two detuned saws and a sub), hard-sync warp, Auto Filter LFO growl
 *   BATTERY  Serum: noise oscillator and bend warp (phase distortion), crushed
 *   DELETE   Simpler on a Voice Memos mic: sliced, retriggered, stepped pitch, sample-rate reduced, band-limited
 *   LONDON   Wavetable: pulse width scan and sub, Auto Filter wobble at the tempo, bloghouse bass
 *   ILOVEMY  Wavetable: five-saw hyperpop supersaw and an octave sparkle
 * Every note is slightly mutated (Synplant): a seeded random for pitch, FM or detune ratio and filter cutoff. The last
 * stage is Pro-L 2's idea: a soft-knee brickwall at 0.92. Auto Pan is the gate, a sidechain duck is the pump.
 *
 *   K1 PUMP    sidechain duck on the beat (a sidechain is how the genre sounds)   the right screen pulses with it
 *   K2 CRUNCH  drive into the limiter, warp amount (sync, bend, FM) and crush     the left screen turns to big pixels
 *   K3 CHOP    Auto Pan gate, Simpler chop rate and re-pitch, Auto Filter depth   the picture is cut into more pieces
 *   K4 SHINE   unison spread, FM index, filter opening and sparkle                a brighter glow around the screens
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct CAlgo {
    f32 oct, cut, env, fe, q, drv;               /* octave; low-pass Hz, its envelope in octaves and rate; Q; drive */
    f32 dec, sc, scr, wob, lr;                   /* amp decay s (0 = held); pitch scoop st and rate; Auto Filter oct and cycles per beat */
    f32 pd, gd, gr, cr, rp;                      /* pump beats per duck; gate depth, Hz; crush; Simpler re-pitch st */
} CAlgo;

static const CAlgo CA[NALGO] = {
    {1, 9000.0f, 0, 0, 0.7f, 0.3f, 0.30f, 7.0f, 25.0f, 0.3f, 2.0f, 1, 0.5f, 8.0f, 0, 0.3f},       /* IPOD */
    {0, 3500.0f, 2.5f, 4.0f, 1.0f, 0.3f, 0, 0, 0, 0.8f, 0.5f, 1, 0.3f, 4.0f, 0, 12.0f},           /* SING */
    {0, 2500.0f, 3.0f, 0.8f, 2.2f, 0.8f, 0, 24.0f, 0.9f, 0.6f, 0.5f, 2, 0.4f, 6.0f, 0, 0},        /* INFOHAZ */
    {-1, 500.0f, 4.0f, 2.0f, 3.0f, 2.5f, 0, 0, 0, 1.5f, 2.0f, 2, 0.8f, 4.0f, 0, 0},               /* CSIRAC */
    {0, 7000.0f, 0, 0, 1.2f, 3.0f, 0.5f, 0, 0, 0.5f, 1.0f, 1, 0.6f, 11.0f, 1.0f, 0},              /* BATTERY */
    {0, 1800.0f, 1.0f, 6.0f, 4.0f, 0.4f, 0, 0, 0, 0.4f, 0.5f, 1, 0.7f, 9.0f, 0.6f, 14.0f},        /* DELETE */
    {-1, 320.0f, 4.0f, 10.0f, 2.6f, 2.2f, 0.6f, 0, 0, 1.8f, 2.0f, 1, 0.5f, 6.0f, 0, 0},           /* LONDON */
    {1, 6000.0f, 1.5f, 8.0f, 1.2f, 1.0f, 0.5f, -3.0f, 20.0f, 0.5f, 1.0f, 1, 0.6f, 12.0f, 0.3f, 5.0f}, /* ILOVEMY */
};

static void computer_block(const Blk *b) { (void)b; }

static f32 step_r(uint32_t seed, int32_t k)      /* one stable random 0..1 per step (a chop, or a mutation) */
{
    uint32_t h = (uint32_t)k * 2654435761u ^ seed;
    h = (h ^ (h >> 15)) * 2246822519u;
    return (f32)((h ^ (h >> 13)) >> 8) * (1.0f / 16777216.0f);
}

static void computer_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0xC0DE5u + v->idx * 7919u;
    if (!v->u[1]) v->u[1] = 0x9E3779B9u + v->idx * 104729u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 6; i++)
            v->ph[i] = 0.0f;
        for (i = 0; i < 14; i++)
            v->s[i] = 0.0f;
    }
    v->u[1] = v->u[1] * 1664525u + 1013904223u + (uint32_t)v->note;      /* Synplant: each note, a new seed */
    v->s[10] = step_r(v->u[1], 1001) - 0.5f;                             /* mutation: pitch, ratio, cutoff */
    v->s[11] = step_r(v->u[1], 1002) - 0.5f;
    v->s[12] = step_r(v->u[1], 1003) - 0.5f;
}

static f32 prol(f32 x)                           /* Pro-L 2: soft knee at 0.7, a brickwall under 0.92 */
{
    f32 a = absf(x), s = a > 0.7f ? 0.7f + 0.22f * softclip((a - 0.7f) * (1.0f / 0.22f)) : a;
    return x < 0.0f ? -s : s;
}

static void computer_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const CAlgo *a = &CA[b->algo];
    int al = b->algo, i, hold = 1 + (int)(a->cr * (1.5f + 6.0f * b->k[1]));
    f32 age = v->age, pk = b->k[0], cr = b->k[1], ch = b->k[2], sh = b->k[3], isr = b->isr;
    f32 rate = 3.0f + 13.0f * ch, cs = age * rate, m1 = 1.0f + 0.6f * v->s[11], lf, pos;
    int32_t ci = ifloor(cs);
    f32 r1 = step_r(v->u[1], ci), r2 = step_r(v->u[1] + 77u, ci), semi, f, f2, f3, idx, am, dam, g, nrm, grate, gdep, fc, det, pp, pr, pdep, rt;
    Svf sv, fa, fb;
    if (al == 5 && ci != (int32_t)v->s[13]) {    /* Simpler: each slice retriggers from its start */
        v->ph[0] = 0.0f;
        v->s[13] = (f32)ci;
    }
    v->s[8] += (f32)n * isr * b->bpm * (1.0f / 60.0f) * a->lr;          /* the Auto Filter / table-scan LFO */
    v->s[8] -= (f32)ifloor(v->s[8]);
    lf = tsin(v->s[8]);
    pos = 0.5f + 0.5f * lf;                      /* the wavetable position */
    semi = v->pitch + b->bend + 12.0f * a->oct + a->sc * exp2fx(-age * a->scr) + v->s[10] * 0.6f + (r1 - 0.5f) * a->rp * ch;
    f = minf(mtof(semi) * isr, 0.2f);
    det = 0.003f + 0.016f * sh;
    f2 = f * (1.0f + det);
    f3 = f * (1.0f - det);
    idx = (0.3f + 2.0f * sh) * VEL_FM(v) * m1 * (0.25f + 0.75f * exp2fx(-age * 6.0f));
    rt = 1.0f + 3.0f * pos * (0.3f + 0.7f * cr);                         /* Serum sync ratio */
    am = a->dec > 0.0f ? exp2fx(-age * 1.4427f / a->dec) : 1.0f;
    dam = (a->dec > 0.0f ? exp2fx(-(age + (f32)n * isr) * 1.4427f / a->dec) : 1.0f) - am;
    dam /= (f32)n;
    fc = a->cut * exp2fx(clampf((sh - 0.5f) * 2.5f + v->s[12] + (r2 - 0.5f) * 1.2f * ch * (al == 5 ? 2.0f : 0.5f)
                                + a->env * (0.5f + 0.5f * sh) * exp2fx(-age * a->fe * 1.4427f) + a->wob * (0.3f + ch) * lf, -3.0f, 4.0f));
    svf_set(&sv, fc, a->q * (0.8f + 0.5f * sh), isr);
    svf_set(&fa, 300.0f + 500.0f * r2, 6.0f, isr);                      /* the slice's two vowel formants */
    svf_set(&fb, 900.0f + 1700.0f * step_r(v->u[1], ci + 55), 7.0f, isr);
    g = 1.0f + a->drv * 0.6f + 7.0f * cr * cr + 2.0f * cr;
    nrm = 1.0f / (1.0f + 0.45f * (g - 1.0f));
    grate = a->gr * (0.6f + 0.8f * ch) * isr;
    gdep = a->gd * ch;
    pr = b->bpm * (1.0f / 60.0f) / a->pd * isr;  /* pump phase per sample, from the note's start */
    pp = fractf(age * pr * (f32)(1.0f / isr));
    pdep = 0.9f * pk;
    for (i = 0; i < n; i++) {
        f32 x, lp, bp, y, gate, pump, l1, b1, b2;
        switch (al) {
        case 0:                                  /* Operator: op3 -> op2 -> op1 and a second carrier */
            x = tsin(v->ph[2]);
            x = 0.55f * tsin(v->ph[0] + idx * tsin(v->ph[1] + 0.5f * idx * x)) + 0.3f * tsin(v->ph[3] + 0.6f * idx * x);
            v->ph[1] += f * 2.0f * m1;  v->ph[2] += f * 3.5f * m1;  v->ph[3] += f * 2.0f;
            break;
        case 1:                                  /* Simpler: a buzzy source, filtered below into vowels */
            x = 0.45f * (saw_bl(v->ph[0], f) + 0.7f * saw_bl(v->ph[1], f2) + 0.7f * saw_bl(v->ph[2], f3));
            break;
        case 2:                                  /* Wavetable: unison saws to pulse along the position */
            x = (1.0f - pos) * 0.42f * (saw_bl(v->ph[0], f) + 0.7f * saw_bl(v->ph[1], f2) + 0.7f * saw_bl(v->ph[2], f3))
                + pos * 0.5f * pulse_bl(v->ph[0], f, 0.5f - 0.35f * pos);
            break;
        case 3:                                  /* Serum: reese, hard-synced slave, sub */
            x = 0.35f * (saw_bl(v->ph[0], f) + saw_bl(v->ph[1], f2)) + 0.4f * saw_bl(v->ph[2], minf(f * rt, 0.45f)) + 0.5f * tsin(v->ph[3]);
            v->ph[3] += f * 0.5f;
            break;
        case 4: {                                /* Serum: bend warp (phase distortion) and the noise oscillator */
            f32 u = v->ph[0], wp = 0.3f + 0.6f * sh;
            u = u + (u * u * u - u) * wp;
            x = 0.6f * (2.0f * u - 1.0f) + 0.5f * noise_s(&v->u[0]);
            break;
        }
        case 5:                                  /* Simpler slices on a phone mic: saw and pulse, chopped */
            x = 0.5f * (saw_bl(v->ph[0], f) + 0.6f * pulse_bl(v->ph[1], f2, 0.5f)) * (1.0f - 0.6f * fractf(cs + (f32)i * rate * isr));
            break;
        case 6:                                  /* Wavetable: pulse width scan, saw and a sub */
            x = 0.5f * pulse_bl(v->ph[0], f, 0.5f - 0.35f * pos) + 0.35f * saw_bl(v->ph[1], f2) + 0.6f * tsin(v->ph[3]);
            v->ph[3] += f * 0.5f;
            break;
        default:                                 /* Wavetable: five detuned saws and an octave sparkle */
            x = 0.3f * (saw_bl(v->ph[0], f) + 0.7f * saw_bl(v->ph[1], f2) + 0.7f * saw_bl(v->ph[2], f3)
                        + 0.5f * saw_bl(v->ph[4], f * (1.0f + 2.0f * det)) + 0.5f * saw_bl(v->ph[5], f * (1.0f - 2.3f * det)))
                + sh * 0.1f * tsin(v->ph[3]);
            v->ph[3] += f * 2.0f;
            v->ph[4] = fractf(v->ph[4] + f * (1.0f + 2.0f * det));  v->ph[5] = fractf(v->ph[5] + f * (1.0f - 2.3f * det));
            break;
        }
        x = softclip(x * g) * nrm;
        SVF_TICK(sv, v->s, x, lp, bp);
        if (al == 1) {                           /* the two formants */
            SVF_TICK(fa, (v->s + 2), x, l1, b1);
            SVF_TICK(fb, (v->s + 4), x, l1, b2);
            y = 0.3f * lp + 2.7f * (fa.k * b1 + 0.7f * fb.k * b2);
        } else
            y = lp + bp * ch * 0.45f + sh * 0.08f * tsin(v->ph[0] * 2.0f);
        if (hold > 1) {                          /* crush: sample and hold */
            if (v->s[6] <= 0.0f) {
                v->s[7] = y;
                v->s[6] = (f32)hold;
            }
            v->s[6] -= 1.0f;
            y = v->s[7];
        }
        gate = 1.0f - gdep * sat(0.5f + 1.5f * tsin(v->s[9]));      /* Auto Pan, as a gate */
        v->s[9] += grate;
        if (v->s[9] >= 1.0f) v->s[9] -= 1.0f;
        pump = 1.0f - pdep * (1.0f - smooth01(pp * 3.5f));
        pp += pr;
        if (pp >= 1.0f) pp -= 1.0f;
        out[i] = prol(y * gate * pump * am * 0.55f);
        am += dam;
        v->ph[0] += f;  if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
        v->ph[1] += f2;  if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
        v->ph[2] += (al == 0 ? 0.0f : (al == 3 ? f * rt : f3));
        if (al == 3 && v->ph[0] < f) v->ph[2] = 0.0f;                    /* hard sync */
        if (al != 0) {
            if (v->ph[2] >= 1.0f) v->ph[2] -= 1.0f;
        }
    }
    for (i = 0; i < 6; i++)
        v->ph[i] -= (f32)ifloor(v->ph[i]);
}

/* ---- picture ---------------------------------------------------------------------------- */
static f32 keyv[16], batt, prog, flash, up_t, run_p, run_t, blink, ink;
static int run_n;
static uint32_t seen, run_seen;

static uint32_t hh(uint32_t a, uint32_t b)
{
    uint32_t h = a * 374761393u + b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static SMALL f32 hr(uint32_t a, uint32_t b) { return (f32)(hh(a, b) & 1023u) * (1.0f / 1023.0f); }

static SMALL void box_(f32 x, f32 y, f32 w, f32 h, f32 fill, f32 lw, f32 a)
{
    g_rect(x, y, w, h, fill * ink);
    g_line(x, y, x + w, y, lw, a * ink);
    g_line(x, y + h, x + w, y + h, lw, a * ink);
    g_line(x, y, x, y + h, lw, a * ink);
    g_line(x + w, y, x + w, y + h, lw, a * ink);
}

/* a little pixelated level meter or bar, in cells of size q */
static SMALL f32 qz(f32 v, f32 q) { return (f32)ifloor(v / q) * q; }

/* what is on the left screen (x0,y0 size 84x56): one scene per algorithm, stepped at ten frames a second */
static APART void screen_l(int sty, f32 tq, f32 pk, f32 cr, f32 ch, f32 sh, f32 lvl, f32 beat)
{
    f32 x0 = 24.0f, y0 = 72.0f, w = 84.0f, h = 56.0f, q = 2.0f + 3.0f * (f32)ifloor(cr * 3.0f), amp = 0.75f + 0.25f * sh;
    int i, nseg = 3 + (int)(ch * 6.0f);
    uint32_t sd = (uint32_t)ifloor(tq * 10.0f);
    g_rect(x0, y0, w, h, 0.07f * ink);
    switch (sty) {
    case 0:                                      /* bubbles rising: the sped-up bubble */
        for (i = 0; i < 6; i++) {
            f32 ph = fractf(tq * (0.25f + 0.1f * (f32)i) + 0.17f * (f32)i), r = 3.0f + (f32)(i % 3) * 2.5f;
            f32 bx = x0 + 10.0f + (f32)i * 13.0f + 3.0f * sin_turns(ph * 2.0f + (f32)i);
            g_ring(qz(bx, q), qz(y0 + h - 4.0f - ph * (h - 8.0f), q), r, 1.1f, amp);
        }
        break;
    case 1:                                      /* detuned saws, a stack of them, ducking with the pump */
        for (i = 0; i < 4; i++) {
            f32 pts[16], d = 0.5f + 0.5f * (1.0f - pk * (1.0f - smooth01(beat * 3.0f)));
            int j;
            for (j = 0; j < 8; j++) {
                f32 u = (f32)j * 0.125f + 0.0125f * (f32)i + tq * 0.05f;
                pts[j * 2] = x0 + 4.0f + (f32)j * 10.0f;
                pts[j * 2 + 1] = y0 + 12.0f + (f32)i * 11.0f + (fractf(u * 3.0f) - 0.5f) * 10.0f * d;
            }
            g_poly(pts, 8, 0, 1.0f, amp * (0.5f + 0.15f * (f32)i));
        }
        break;
    case 2:                                      /* the freefall: columns dropping */
        for (i = 0; i < 9; i++) {
            f32 hh_ = (1.0f - fractf(tq * 0.45f + 0.09f * (f32)i)) * (h - 8.0f);
            g_rect(qz(x0 + 5.0f + (f32)i * 8.5f, q), y0 + h - 4.0f - qz(hh_, q), 5.0f, qz(hh_, q) + 1.0f, 0.7f * amp * ink);
        }
        break;
    case 3:                                      /* a wall: blocks heaving */
        for (i = 0; i < 7; i++) {
            f32 u = 0.5f + 0.5f * sin_turns(tq * (0.4f + 0.07f * (f32)i) + 0.15f * (f32)i), hb = qz(10.0f + u * (h - 18.0f), q);
            g_rect(x0 + 4.0f + (f32)i * 11.5f, y0 + h - 3.0f - hb, 9.0f, hb, 0.8f * amp * ink);
        }
        break;
    case 4:                                      /* industrial noise: tears and static blocks */
        for (i = 0; i < nseg + 2; i++) {
            f32 yy = y0 + 3.0f + hr(sd, (uint32_t)i) * (h - 6.0f), ww = 10.0f + hr(sd, (uint32_t)i + 40u) * 60.0f;
            g_rect(x0 + hr(sd, (uint32_t)i + 80u) * (w - ww), qz(yy, q), ww, q, 0.9f * amp * ink);
        }
        break;
    case 5:                                      /* a waveform cut into chops */
        for (i = 0; i < nseg; i++) {
            f32 pts[12], xa = x0 + 4.0f + (f32)i * (w - 8.0f) / (f32)nseg, wd = (w - 8.0f) / (f32)nseg * 0.7f;
            int j;
            for (j = 0; j < 6; j++) {
                pts[j * 2] = xa + wd * (f32)j / 5.0f;
                pts[j * 2 + 1] = y0 + h * 0.5f + (h * 0.35f) * (0.3f + 0.7f * hr(sd >> 2, (uint32_t)i)) * sin_turns(((f32)j * 0.2f + (f32)i * 0.31f));
            }
            g_poly(pts, 6, 0, 1.3f, amp);
        }
        break;
    case 6:                                      /* a level meter: bloghouse bass */
        for (i = 0; i < 10; i++) {
            f32 u = sat(lvl * 2.2f * (0.4f + 0.6f * hr(sd >> 1, (uint32_t)i)) + (i < 3 ? 0.3f : 0.0f)), hb = qz(u * (h - 8.0f), q);
            g_rect(x0 + 4.0f + (f32)i * 8.0f, y0 + h - 4.0f - hb, 6.0f, hb + 1.0f, 0.8f * amp * ink);
        }
        break;
    default:                                     /* hyperpop sparkles */
        for (i = 0; i < 6; i++) {
            f32 sx = x0 + 6.0f + hr(sd >> 2, (uint32_t)i) * (w - 12.0f), sy = y0 + 6.0f + hr(sd >> 2, (uint32_t)i + 9u) * (h - 12.0f);
            f32 r = (3.0f + 4.0f * hr(sd >> 2, (uint32_t)i + 19u)) * (0.6f + 0.4f * sh);
            g_line(sx - r, sy, sx + r, sy, 1.0f, amp);
            g_line(sx, sy - r, sx, sy + r, 1.0f, amp);
        }
        break;
    }
}

static APART void draw_room(f32 sh)
{
    int i;
    f32 pts[12];
    for (i = 0; i < 7; i++) {                    /* game cartridges on a shelf */
        f32 x = 14.0f + (f32)i * 13.0f;
        g_rect(x, 24.0f, 10.0f, 18.0f, 0.3f * ink);
        g_rect(x + 1.5f, 28.0f, 7.0f, 7.0f, 0.75f * ink);
        g_rect(x + 2.0f, 40.0f, 6.0f, 2.0f, 0.1f * ink);
    }
    g_line(10.0f, 45.0f, 106.0f, 45.0f, 1.4f, 0.7f * ink);
    /* the cat on the right monitor: ears and head over its top edge */
    g_ellipse(172.0f, 80.0f, 24.0f, 14.0f, 0.0f, 0.35f * ink);
    pts[0] = 152.0f; pts[1] = 76.0f; pts[2] = 157.0f; pts[3] = 58.0f; pts[4] = 166.0f; pts[5] = 71.0f;
    g_fill(pts, 3, 0.45f * ink);
    pts[0] = 178.0f; pts[1] = 71.0f; pts[2] = 187.0f; pts[3] = 58.0f; pts[4] = 192.0f; pts[5] = 76.0f;
    g_fill(pts, 3, 0.45f * ink);
    /* the right monitor (the terminal), the left CRT, their stands */
    g_mode(G_PAINT);
    g_rect(130.0f, 78.0f, 96.0f, 70.0f, 0.0f);
    g_rect(12.0f, 60.0f, 104.0f, 92.0f, 0.0f);
    g_mode(G_MAX);
    box_(130.0f, 78.0f, 96.0f, 70.0f, 0.12f, 1.8f, 0.9f);
    box_(138.0f, 86.0f, 80.0f, 50.0f, 0.04f, 1.0f, 0.5f);
    box_(12.0f, 60.0f, 104.0f, 92.0f, 0.12f, 2.0f, 0.95f);
    box_(22.0f, 70.0f, 88.0f, 60.0f, 0.0f, 1.2f, 0.6f);
    g_rect(54.0f, 152.0f, 28.0f, 8.0f, 0.3f * ink);
    g_rect(164.0f, 148.0f, 14.0f, 14.0f, 0.3f * ink);
    g_line(40.0f, 161.0f, 96.0f, 161.0f, 2.0f, 0.7f * ink);
    g_line(150.0f, 162.0f, 194.0f, 162.0f, 2.0f, 0.7f * ink);
    g_line(8.0f, 176.0f, 232.0f, 176.0f, 1.8f, 0.8f * ink);            /* the desk */
    for (i = 0; i < 3; i++)                      /* cables off the desk: a tangle */
        {
            f32 y = 168.0f + 4.0f * (f32)i;
            f32 xs = 100.0f + 26.0f * (f32)i;
            pts[0] = xs; pts[1] = 162.0f; pts[2] = xs + 20.0f; pts[3] = y + 14.0f;
            pts[4] = xs + 40.0f - 15.0f * (f32)i; pts[5] = 176.0f; pts[6] = xs + 60.0f; pts[7] = 185.0f + 4.0f * (f32)i;
            g_poly(pts, 4, 0, 1.2f, (0.45f + 0.1f * (f32)i) * ink);
        }
    g_ellipse(210.0f, 164.0f, 7.0f, 4.0f, 0.0f, 0.4f * ink);          /* a mouse */
    (void)sh;
}

static APART void draw_keys(void)
{
    int i;
    box_(54.0f, 188.0f, 130.0f, 22.0f, 0.1f, 1.4f, 0.9f);
    for (i = 1; i < 16; i++)
        g_line(54.0f + (f32)i * 8.125f, 188.0f, 54.0f + (f32)i * 8.125f, 210.0f, 0.8f, 0.75f * ink);
    for (i = 0; i < 16; i++)
        if (keyv[i] > 0.04f)
            g_rect(55.0f + (f32)i * 8.125f, 189.0f, 7.0f, 20.0f, keyv[i] * 0.85f * ink);
}

static SMALL void computer_draw(const Vis *vis)
{
    f32 dt = vis->dt, t = vis->t, pk = vis->k[0], cr = vis->k[1], ch = vis->k[2], sh = vis->k[3], lvl = vis->level;
    f32 tq, tgt, bx, gl;
    int style = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, nf;

    if (vis->fresh) {
        int j;
        seen = vis->notes;
        run_seen = vis->hand;
        run_n = 0;
        for (j = 0; j < 16; j++)
            keyv[j] = 0.0f;
        batt = 1.0f;
        prog = 0.0f;
        flash = up_t = 0.0f;
    }
    if (vis->notes != seen) {                    /* a note: its key lights */
        seen = vis->notes;
        keyv[(int)vis->last_pitch & 15] = 1.0f;
        blink = 1.0f;
    }
    if (vis->hand != run_seen) {                 /* (hidden) eight notes, each higher than the last and none late: one up */
        run_seen = vis->hand;
        if (run_t > 3.0f)                        /* (ready again once the playing has stopped) */
            run_n = 0;
        if (run_n >= 0)
            run_n = vis->hand_pitch > run_p && run_t < 0.5f ? run_n + 1 : 1;
        run_p = vis->hand_pitch;
        run_t = 0.0f;
        if (run_n == 8 && EGGS_ON) {
            run_n = -1;
            up_t = 1.0f;
            flash = 1.0f;
            eng_cue(CUE_PIP);
        }
    }
    run_t += dt;
    for (i = 0; i < 16; i++)
        keyv[i] = qz(maxf(0.0f, keyv[i] - dt * 3.0f), 0.1f);
    blink = maxf(0.0f, blink - dt * 4.0f);
    flash = maxf(0.0f, flash - dt * 1.5f);
    tgt = style == 4 ? 0.3f - 0.3f * sat(lvl * 3.0f) : 1.0f - 0.7f * sat(lvl * 2.5f);
    batt += (tgt - batt) * minf(1.0f, dt * 1.5f);
    prog += dt * (0.05f + 0.1f * lvl) * (style == 2 ? -1.0f : 1.0f);
    prog = fractf(prog);
    tq = (f32)ifloor(t * 10.0f) * 0.1f;
    ink = 1.0f;

    g_mode(G_MAX);
    draw_room(sh);
    draw_keys();
    screen_l(style, tq, pk, cr, ch, sh, lvl, vis->beat);

    /* the right screen: a terminal, its lines and a cursor; it pulses with the pump */
    gl = qz(pk * (1.0f - vis->beat), 0.25f);
    g_rect(139.0f, 87.0f, 78.0f, 48.0f, 0.04f + 0.3f * gl);
    nf = 3 + (int)(ch * 3.0f);
    for (i = 0; i < 5; i++)
        g_rect(144.0f, 93.0f + (f32)i * 8.0f, 14.0f + 8.0f * (f32)((i * 5 + nf) % 7), 2.5f, 0.75f);
    g_rect(144.0f + 6.0f * (f32)((nf + 1) % 5), 93.0f + 40.0f, 5.0f, 3.5f, ((int)(t * 2.0f) & 1) ? 0.9f : 0.2f);

    g_line(120.0f, 86.0f, 120.0f, 86.0f, 1.0f, 0.0f);

    /* the battery on the wall, its cells drain as the playing gets loud */
    box_(150.0f, 22.0f, 54.0f, 22.0f, 0.1f, 1.6f, 0.9f);
    g_rect(204.0f, 29.0f, 5.0f, 8.0f, 0.8f);
    for (i = 0; i < 4; i++)
        if (batt > 0.12f + 0.22f * (f32)i && !(style == 4 && i == 0 && ((int)(t * 4.0f) & 1)))
            g_rect(153.0f + (f32)i * 12.5f, 25.0f, 10.0f, 16.0f, 0.85f);

    /* power led and the progress bar along the bottom */
    g_disc(64.0f, 143.0f, 2.5f, 0.3f + 0.7f * blink);
    box_(30.0f, 222.0f, 180.0f, 9.0f, 0.0f, 1.2f, 0.9f);
    bx = qz(prog * 176.0f, 6.0f);
    g_rect(32.0f, 224.0f, bx, 5.0f, 0.85f);

    /* the glow round the screens: brighter with SHINE */
    g_mode(G_ADD);
    gl = qz(0.04f + 0.22f * sh, 0.04f);
    g_glow(66.0f, 100.0f, 80.0f, gl);
    g_glow(178.0f, 112.0f, 62.0f, gl * 0.8f + 0.5f * flash);
    g_mode(G_MAX);

    if (up_t > 0.0f) {                           /* one up */
        f32 u = 1.0f - up_t;
        up_t -= dt * 0.45f;
        g_text(120.0f, 120.0f - 40.0f * ease_out(u), "1UP", 15.0f, 2.6f, sat(up_t * 4.0f), 1);
    }
}

const InstDef inst_computer = {
    "COMPUTER",
    {110, 200, 255},
    {"PUMP", "CRUNCH", "CHOP", "SHINE"},
    {"IPOD", "SING", "INFOHAZ", "CSIRAC", "BATTERY", "DELETE", "LONDON", "ILOVEMY"},
    {{50, 50, 30, 50}, 0, {0, 40, 80, 30}, {0, 55, 0, 0}, {22, 3, 12, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    computer_block, computer_note, computer_render, 0, computer_draw,
};
