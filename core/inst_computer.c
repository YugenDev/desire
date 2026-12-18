/* COMPUTER: Ninajirachi, "I Love My Computer" (2025), as her basses. Every algorithm is one bass, named after a track; a
 * played C4 sounds one or two octaves down (C3 or C2) with a clean sine sub under it. Research: scratchpad nj.md (T76).
 * Verified (page read): "Start Small (Growth Mix)" breakdown, her words: the pre-drop bass is "a basic organ-style bass" in
 * Ableton Wavetable with filtering and Overdrive; the drop is two sounds, a one-shot sample (filters, OTT, Overdrive) and a
 * layered Operator sound with the same processing plus iZotope Trash 2; the bass is split over four tracks so the sub and
 * the tops are processed apart from the "meaty bass" part. Reviews (read): "London Song" opens with "a blown-out, crunchy
 * bass thump"; "Battery Death" is "Zedd-era maximalism" into industrial noise; "F*ck My Computer" a "Steve Aoki-style
 * thrasher"; "CSIRAC" a "mind-melting dubstep love letter"; "Infohazard" a trance "freefall"; "iPod Touch" a "gleaming soap
 * bubble"; Blumiere is bubblegum bass. Search summary only: Ableton Wavetable, Auto Pan, Auto Filter and Serum on "F*ck My
 * Computer" (Mix with the Masters, 403). INFERENCE: no source gives any bass patch, so every waveform and setting below is
 * a rebuild from those words. The sub is kept clean and apart, as she splits it. The picture is the cover, her room; the
 * hidden thing from PIP's slot is untouched (eight notes rising, one up). The ink is a CRT's blue-white glow.
 *
 *   LONDON   London Song: a sine thump that dives 14 st in 25 ms, a blown-out saw pair, heavy drive (wording V, patch I)
 *   START    Start Small: organ-style bass, sine drawbars 1 2 3 (4 6 with SHINE), then Overdrive (V idea, patch I)
 *   GROWTH   Start Small (Growth Mix) drop: 2-op FM growl (Operator), a saw layer, OTT-like upward saturation (I)
 *   CSIRAC   CSIRAC: reese, three detuned saws, a resonant Auto Filter wobble at the tempo (genre V, patch I)
 *   FMYPC    F*ck My Computer: hard-synced saw stack, Auto Pan gate and Auto Filter growl (tools S, patch I)
 *   BATTERY  Battery Death: bend-warped saw plus noise, crushed, industrial (wording V, patch I)
 *   INFOHAZ  Infohazard: trance saw stack that falls 12 st onto the note, the freefall (I)
 *   IPOD     iPod Touch: bubblegum-bass FM pluck with an upward bubble blip, short (I)
 * Every note is slightly mutated (Synplant, inference): a seeded random for cutoff, FM index and 5 cents of pitch. The last
 * stage is Pro-L 2's idea: a soft-knee brickwall at 0.92. A sidechain duck is the pump.
 *
 *   K1 PUMP    sidechain duck on the beat, 0 = none (a sidechain is how the genre sounds)  the right screen pulses with it
 *   K2 CRUNCH  drive into the limiter, warp/FM amount, and crush on the noisy basses       the left screen turns to big pixels
 *   K3 CHOP    wobble depth and rate (0 = a steady bass), Auto Pan gate on FMYPC           the picture is cut into more pieces
 *   K4 SHINE   filter opening, unison spread, upper drawbars and FM brightness              a brighter glow around the screens
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct CAlgo {
    f32 oct, sub, cut, env, fe, q, drv;          /* octave of the main oscillators; sub level (an octave below them); low-pass Hz, its
                                                  * envelope in octaves and rate; Q; drive */
    f32 dec, sc, scr, wob, lr;                   /* amp decay s (0 = held); pitch dive st and rate; Auto Filter oct and cycles per beat */
    f32 pd, gd, gr, cr, lev;                     /* pump beats per duck; gate depth, Hz; crush; level (the algorithms against each other) */
} CAlgo;

static const CAlgo CA[NALGO] = {
    {-1, 0.70f, 1600.0f, 0.5f, 6.0f, 0.8f, 2.0f, 0, 14.0f, 40.0f, 1.5f, 1.0f, 1, 0, 0, 0, 0.227f},    /* LONDON */
    {-2, 0.00f, 500.0f, 1.5f, 3.0f, 1.2f, 1.5f, 0, 0, 0, 1.5f, 1.0f, 1, 0, 0, 0, 0.313f},    /* START */
    {-1, 0.55f, 1400.0f, 2.0f, 3.0f, 1.8f, 1.5f, 0, 0, 0, 1.2f, 1.0f, 1, 0, 0, 0, 0.205f},    /* GROWTH */
    {-1, 0.55f, 700.0f, 2.0f, 2.0f, 3.0f, 1.2f, 0, 0, 0, 2.2f, 2.0f, 1, 0, 0, 0, 0.248f},    /* CSIRAC */
    {-1, 0.55f, 1100.0f, 2.0f, 4.0f, 2.2f, 1.8f, 0, 0, 0, 1.4f, 2.0f, 1, 0.8f, 6.0f, 0, 0.274f},    /* FMYPC */
    {-1, 0.55f, 1500.0f, 1.0f, 2.0f, 1.4f, 3.0f, 0, 0, 0, 0.8f, 1.0f, 1, 0, 0, 0.9f, 0.273f},    /* BATTERY */
    {-1, 0.55f, 1300.0f, 2.0f, 3.0f, 2.0f, 1.2f, 0, 12.0f, 26.0f, 0.5f, 1.0f, 1, 0, 0, 0, 0.246f},    /* INFOHAZ */
    {-1, 0.60f, 2200.0f, 1.5f, 6.0f, 1.0f, 0.8f, 0.45f, -5.0f, 30.0f, 0.3f, 1.0f, 1, 0, 0, 0, 0.332f},    /* IPOD */
};

static void computer_block(const Blk *b) { (void)b; }

static f32 step_r(uint32_t seed, int32_t k)      /* one stable random 0..1 per step (a mutation) */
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
    v->s[10] = step_r(v->u[1], 1001) - 0.5f;                             /* mutation: pitch, FM index, cutoff */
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
    int al = b->algo, i, hold;
    f32 age = v->age, pk = b->k[0], cr = b->k[1], ch = b->k[2], sh = b->k[3], isr = b->isr;
    f32 m1 = 1.0f + 0.6f * v->s[11], lf, pos, hf, hmix;
    f32 semi, f, f2, f3, fs, idx, am, dam, g, nrm, grate, gdep, fc, det, pp, pr, rt, wd;
    Svf sv;
    v->s[8] += (f32)n * isr * b->bpm * (1.0f / 60.0f) * a->lr * (0.5f + ch);    /* the Auto Filter LFO, in cycles per beat */
    v->s[8] -= (f32)ifloor(v->s[8]);
    lf = tsin(v->s[8]);
    pos = 0.5f + 0.5f * lf;                      /* the sync / table position */
    semi = v->pitch + b->bend + 12.0f * a->oct + a->sc * exp2fx(-age * a->scr) + v->s[10] * 0.1f;
    f = minf(mtof(semi) * isr, 0.2f);
    fs = f * 0.5f;                               /* the sub, an octave below the oscillators */
    det = 0.006f + 0.02f * sh;
    f2 = f * (1.0f + det);
    f3 = f * (1.0f - det);
    idx = (0.6f + 2.4f * sh) * VEL_FM(v) * m1 * (0.3f + 0.7f * exp2fx(-age * 5.0f)) * (1.0f + 0.5f * ch * lf);
    rt = 1.0f + 3.0f * pos * (0.3f + 0.7f * cr);                         /* Serum sync ratio */
    am = a->dec > 0.0f ? exp2fx(-age * 1.4427f / a->dec) : 1.0f;
    dam = (a->dec > 0.0f ? exp2fx(-(age + (f32)n * isr) * 1.4427f / a->dec) : 1.0f) - am;
    dam /= (f32)n;
    wd = a->wob * (0.1f + 1.4f * ch);
    fc = a->cut * exp2fx(clampf((sh - 0.5f) * 2.5f + v->s[12] * 0.8f
                                + a->env * (0.5f + 0.5f * sh) * exp2fx(-age * a->fe * 1.4427f) + wd * lf, -3.0f, 4.0f));
    svf_set(&sv, fc, a->q * (0.8f + 0.5f * sh), isr);
    g = 1.0f + a->drv * 0.6f + 6.0f * cr * cr + 2.0f * cr;
    nrm = 1.0f / (1.0f + 0.45f * (g - 1.0f));
    grate = a->gr * (0.6f + 0.8f * ch) * isr;
    gdep = a->gd * ch;
    pr = b->bpm * (1.0f / 60.0f) / a->pd * isr;  /* pump phase per sample, from the note's start */
    pp = fractf(age * pr * (f32)(1.0f / isr));
    hf = a->cr * 7.0f * cr;                      /* crush: a hold of 2..8 samples, faded in over the first of the travel */
    hold = 2 + (int)hf;
    hmix = sat(hf);
    for (i = 0; i < n; i++) {
        f32 x, lp, bp, y, gate, pump, sb;
        switch (al) {
        case 0:                                  /* a blown-out saw pair under a hard drive */
            x = 0.5f * (saw_bl(v->ph[0], f) + 0.8f * saw_bl(v->ph[1], f2));
            break;
        case 1:                                  /* organ drawbars: 1, 2, 3 and with SHINE 4, 6 */
            x = 0.6f * tsin(v->ph[0]) + 0.3f * tsin(v->ph[1]) + (0.22f + 0.1f * sh) * tsin(v->ph[0] * 2.0f)
                + 0.14f * tsin(v->ph[0] * 3.0f) + sh * (0.12f * tsin(v->ph[0] * 4.0f) + 0.1f * tsin(v->ph[0] * 6.0f));
            break;
        case 2:                                  /* Operator: carrier, a ratio-2 modulator, and a saw layer */
            x = 0.65f * tsin(v->ph[0] + idx * tsin(v->ph[1])) + 0.2f * saw_bl(v->ph[2], f3);
            v->ph[1] += f * 2.0f;
            break;
        case 3:                                  /* reese: three detuned saws */
            x = 0.4f * (saw_bl(v->ph[0], f) + saw_bl(v->ph[1], f2) + saw_bl(v->ph[2], f3));
            break;
        case 4:                                  /* Serum: master saw, a hard-synced slave, a detuned saw */
            x = 0.4f * saw_bl(v->ph[0], f) + 0.4f * saw_bl(v->ph[2], minf(f * rt, 0.45f)) + 0.25f * saw_bl(v->ph[1], f2);
            break;
        case 5: {                                /* bend warp (phase distortion) of a saw, and noise */
            f32 u = v->ph[0], wp = 0.25f + 0.55f * sh;
            u = u + (u * u * u - u) * wp;
            x = 0.55f * (2.0f * u - 1.0f - blep(v->ph[0], f)) + 0.3f * saw_bl(v->ph[1], f2) + 0.25f * noise_s(&v->u[0]);
            break;
        }
        case 6:                                  /* the trance saw stack */
            x = 0.4f * (saw_bl(v->ph[0], f) + 0.9f * saw_bl(v->ph[1], f2) + 0.9f * saw_bl(v->ph[2], f3));
            break;
        default:                                 /* the bubble: a sine with a ratio-2 FM blip */
            x = 0.7f * tsin(v->ph[0] + idx * tsin(v->ph[1]));
            v->ph[1] += f * 2.0f;
            break;
        }
        x = softclip(x * g) * nrm;
        if (al == 2)                             /* OTT: the quiet parts are lifted */
            x = softclip(x * 2.2f) * 0.8f;
        SVF_TICK(sv, v->s, x, lp, bp);
        (void)bp;
        y = lp;
        if (hmix > 0.0f) {                       /* crush: sample and hold */
            if (v->s[6] <= 0.0f) {
                v->s[7] = y;
                v->s[6] = (f32)hold;
            }
            v->s[6] -= 1.0f;
            y += (v->s[7] - y) * hmix;
        }
        sb = a->sub * tsin(v->ph[3]);            /* the sub stays clean and apart */
        v->ph[3] += fs;
        gate = 1.0f - gdep * sat(0.5f + 1.5f * tsin(v->s[9]));      /* Auto Pan, as a gate */
        v->s[9] += grate;
        if (v->s[9] >= 1.0f) v->s[9] -= 1.0f;
        pump = 1.0f - 0.9f * pk * (1.0f - smooth01(pp * 3.5f));
        pp += pr;
        if (pp >= 1.0f) pp -= 1.0f;
        out[i] = prol((y + sb) * gate * pump * am * a->lev);
        am += dam;
        v->ph[0] += f;  if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
        v->ph[1] += (al == 1 ? f * (1.0f + 0.004f) : (al == 2 || al == 7 ? 0.0f : f2));
        v->ph[2] += (al == 4 ? f * rt : f3);
        if (al == 4 && v->ph[0] < f) v->ph[2] = 0.0f;                    /* hard sync */
        if (v->ph[2] >= 1.0f) v->ph[2] -= 1.0f;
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
    0.761f,
    computer_block, computer_note, computer_render, 0, computer_draw,
};
