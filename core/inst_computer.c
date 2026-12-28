/* LIBERTIES: Fontaines D.C. (Dublin) as eight sounds and a night on the river. The name is a Dublin neighbourhood; the file
 * keeps its old name and symbol. An unofficial tribute: no logos, covers, likeness or lyrics.
 * Confidence: V = the band or producer said it, S = press, Wikipedia or a search summary of them, I = inference, my rebuild.
 *   Dan Carey produced the first three albums; he also played swarmatron, synthesizer and effects on Skinty Fia (S, W-SF).
 *   Dogrel: "Most of the album was played live from start to finish" (V, O'Connell, DIY); a "more jangly than jagged" twin
 *   guitar attack (S, Pitchfork in W-DG). A Hero's Death: more dream-like and psychedelic (S, W-HD); Carey built "a sort of
 *   castle of amps around the drum-kit" (V, Hot Press).
 *   O'Connell: a spring reverb "since day one" and the Soundgas 636p, "based on the preamp channel on a Grampian spring
 *   reverb unit" (V, Guitar World). Fender Twin and Deluxe Reverb, a '64 Mustang (S, PG-25). Curley: Fender Twin, Jazzmaster,
 *   tremolo and feedback-prone pedals (S, PG-25, PG). Deegan: Jazz and P basses, Bass VI, Ampeg V-4B, SansAmp, Darkglass,
 *   Boss TR-2 tremolo (S, PG-25). Chatten: accordion on Skinty Fia (S, W-SF). Romance (James Ford): strings, Mellotron,
 *   Therevox, Moog (S, W-RM; V, Curley: "all Mellotron", via search summary).
 *   Every patch and setting below is INFERENCE (I): no source gives a synth or pedal setting.
 *   Pictures: A Hero's Death and Romance art are not drawn; Romance-era shows used "acidic" colour (S, search summary),
 *   hence an acid-leaning green. The river, terraces, bridge, moon and the signs are my own generic scene (I).
 * Sources: W-SF en.wikipedia.org/wiki/Skinty_Fia  W-RM en.wikipedia.org/wiki/Romance_(Fontaines_D.C._album)
 *   W-HD en.wikipedia.org/wiki/A_Hero%27s_Death  W-DG en.wikipedia.org/wiki/Dogrel
 *   DIY diymag.com/feature/fontaines-dc-dogrel-interview-2019-hyundai-mercury-prize
 *   Hot Press hotpress.com/music/interview-producer-dan-carey-on-reuniting-with-fontaines-d-c-for-a-heros-death-22824569
 *   Guitar World guitarworld.com/features/fontaines-dc-carlos-oconnell-romance
 *   PG-25 premierguitar.com/videos/rig-rundown/fontaines-dc-2025   PG premierguitar.com/videos/rig-rundown/fontaines-d-c
 *
 *   COBBLE   a driving picked post-punk bass an octave down: click, saw and pulse, an amp's drive (Deegan's rig S, patch I)
 *   JANGLE   thin single-coil pulses with a twelve-string octave, a bright pluck closing (jangle S, patch I)
 *   TANK     guitar into a spring unit: a hot preamp and a drip of falling chirp on each note (spring V, patch I)
 *   HOWL     overdriven guitar whose own feedback climbs to the twelfth and wails (feedback pedals S, patch I)
 *   SWARM    four saws drifting apart over a resonant filter, the monotone drone (swarmatron S, patch I)
 *   BELLOWS  accordion: two reeds beating and one an octave up, a bellows swell (accordion S, patch I)
 *   REELS    tape strings: three saws with wow and flutter, slow to speak (Mellotron V, patch I)
 *   MUTTER   a flat spoken-sung voice: a buzz through two vowel formants, sliding in from under (I)
 * The hidden thing is as it was (eight notes rising): a heart goes up from the bridge.
 *
 *   K1 DRONE  an open-string drone under each note: the octave below and the fifth    the moon throws more rings
 *   K2 GRIT   preamp drive and hiss (eased off high up, so it does not alias)        rain, and the river chops
 *   K3 TREM   tremolo in eighths of the tempo, depth                                 the street lamps throb with it
 *   K4 HAZE   the tone opens, detune and wow widen                                   fog, wider halos round the lamps
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct LAlgo {
    f32 oct, cut, env, fe, q, drv;               /* octave; low-pass Hz, its envelope in octaves and rate; Q; drive */
    f32 dec, atk, scoop, lev;                    /* amp decay s (0 = held); swell s; semitones it slides in from; level */
} LAlgo;

static const LAlgo LA[NALGO] = {
    {-1, 500.0f, 2.6f, 9.0f, 1.3f, 1.8f, 2.5f, 0.0f, 0.0f, 0.558f},        /* COBBLE */
    { 0, 2200.0f, 1.8f, 5.0f, 0.8f, 0.5f, 1.8f, 0.0f, 0.0f, 0.475f},       /* JANGLE */
    { 0, 2400.0f, 0.8f, 4.0f, 0.9f, 2.6f, 0.0f, 0.0f, 0.0f, 0.564f},       /* TANK */
    { 0, 1900.0f, 0.5f, 1.0f, 1.6f, 3.6f, 0.0f, 0.03f, -0.5f, 0.597f},     /* HOWL */
    {-1, 800.0f, 1.4f, 0.6f, 2.8f, 1.0f, 0.0f, 0.25f, 0.0f, 0.546f},       /* SWARM */
    { 0, 2600.0f, 0.3f, 3.0f, 0.7f, 0.6f, 0.0f, 0.06f, -0.15f, 0.419f},    /* BELLOWS */
    { 0, 2000.0f, 0.6f, 1.0f, 0.7f, 0.4f, 0.0f, 0.12f, 0.0f, 0.527f},      /* REELS */
    { 0, 3200.0f, 0.0f, 1.0f, 0.7f, 1.2f, 0.0f, 0.02f, -2.0f, 0.486f},     /* MUTTER */
};

static const f32 VOWEL[4][2] = {{650.0f, 1100.0f}, {500.0f, 1500.0f}, {400.0f, 850.0f}, {730.0f, 1250.0f}};

static void computer_block(const Blk *b) { (void)b; }

static void computer_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0xD0B11u + v->idx * 7919u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 6; i++)
            v->ph[i] = 0.0f;
        for (i = 0; i < 14; i++)
            v->s[i] = 0.0f;
    }
    v->u[1] = (v->u[1] + (uint32_t)v->note) * 1664525u + 1013904223u;    /* which vowel MUTTER says next */
}

static f32 rail(f32 x)                           /* a soft knee at 0.7, never past 0.92 */
{
    f32 a = absf(x), s = a > 0.7f ? 0.7f + 0.22f * softclip((a - 0.7f) * (1.0f / 0.22f)) : a;
    return x < 0.0f ? -s : s;
}

static void computer_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const LAlgo *a = &LA[b->algo];
    int al = b->algo, i;
    f32 age = v->age, dr = b->k[0], gr = b->k[1], tm = b->k[2], hz = b->k[3], isr = b->isr;
    f32 semi, f, f2, f3, det, wow, fc, g, nrm, hiss, am, dam, atk, datk, tg, dtg, tph, hi, chirp, cf, dcf, fb, lev;
    f32 p0 = v->ph[0], p1 = v->ph[1], p2 = v->ph[2], p3 = v->ph[3], p4 = v->ph[4], p5 = v->ph[5], step2, f5, fbm;
    Svf sv, sv2 = {0};

    v->s[8] += (f32)n * isr * (0.7f + 0.3f * v->r1);             /* wow (slow) and flutter */
    v->s[8] -= (f32)ifloor(v->s[8]);
    v->s[9] += (f32)n * isr * 6.3f;
    v->s[9] -= (f32)ifloor(v->s[9]);
    wow = hz * (0.09f * tsin(v->s[8]) + 0.025f * tsin(v->s[9])) * (al == 6 ? 1.0f : (al == 1 || al == 5 ? 0.25f : 0.1f));
    semi = v->pitch + b->bend + 12.0f * a->oct + a->scoop * exp2fx(-age * 14.0f) + wow;
    f = minf(mtof(semi) * isr, 0.2f);
    det = (al == 4 ? 0.006f + 0.022f * hz : al == 5 ? 0.004f + 0.01f * hz : 0.002f + 0.008f * hz);
    f2 = f * (1.0f + det);
    f3 = f * (1.0f - det * 1.13f);

    hi = sat((96.0f - semi) * (1.0f / 30.0f));                   /* 1 low down, 0 at C7: how hard it may be driven */
    g = 1.0f + (a->drv + 5.0f * gr * gr + 1.5f * gr) * hi;
    nrm = 1.0f / (1.0f + 0.5f * (g - 1.0f));
    hiss = 0.015f * gr * gr + (al == 6 ? 0.004f : 0.0f);
    fc = a->cut * exp2fx((hz - 0.5f) * 1.8f + a->env * (0.4f + 0.6f * v->vel * (1.0f / 127.0f)) * exp2fx(-age * a->fe * 1.4427f));
    if (al == 7)
        fc = a->cut * exp2fx((hz - 0.5f) * 1.2f);
    else
        fc = minf(fc + mtof(semi) * 0.6f, 12000.0f);             /* the filter follows the keys */
    svf_set(&sv, fc, al == 7 ? 0.7f : a->q * (0.8f + 0.4f * hz), isr);
    if (al == 7) {                                               /* the two formants, the mouth opening as it starts */
        const f32 *vw = VOWEL[(v->u[1] >> 9) & 3u];
        f32 open = 0.75f + 0.25f * (1.0f - exp2fx(-age * 8.0f));
        svf_set(&sv, vw[0] * open, 7.0f, isr);
        svf_set(&sv2, vw[1] * (0.85f + 0.3f * hz), 9.0f, isr);
    }

    am = a->dec > 0.0f ? exp2fx(-age * 1.4427f / a->dec) : 1.0f;
    dam = ((a->dec > 0.0f ? exp2fx(-(age + (f32)n * isr) * 1.4427f / a->dec) : 1.0f) - am) / (f32)n;
    if (al == 0)
        am = 0.35f + 0.65f * am, dam *= 0.65f;                   /* (a bass string rings on) */
    else if (al == 1)
        am = 0.25f + 0.75f * am, dam *= 0.75f;
    atk = a->atk > 0.0f ? smooth01(age / a->atk) : 1.0f;
    datk = ((a->atk > 0.0f ? smooth01((age + (f32)n * isr) / a->atk) : 1.0f) - atk) / (f32)n;
    atk = 0.15f + 0.85f * atk;
    datk *= 0.85f;

    tph = fractf(age * b->bpm * (2.0f / 60.0f));                 /* the tremolo, eighths from the note's start */
    tg = 1.0f - tm * (0.42f - 0.42f * cos_turns(tph));
    dtg = (1.0f - tm * (0.42f - 0.42f * cos_turns(tph + (f32)n * isr * b->bpm * (2.0f / 60.0f))) - tg) / (f32)n;
    lev = a->lev * (1.0f + 0.45f * tm);

    chirp = al == 2 ? exp2fx(-age * 11.0f) * sat(age * 400.0f) : 0.0f;       /* the spring's drip */
    cf = (500.0f + 3200.0f * exp2fx(-fractf(age * 9.0f) * 3.0f)) * isr;
    dcf = -cf * 12.0f * isr;
    fb = al == 3 ? smooth01((age - 0.15f) * 0.8f) : 0.0f;                    /* the feedback climbing */

    fbm = 0.04f * tsin(v->s[9]);                                             /* (and wavering) */
    hiss += 0.06f * fb;
    fb *= 0.6f;
    step2 = al == 3 ? f * 3.0f : (al == 1 || al == 5 ? minf(f3 * 2.0f, 0.4f) : f3);
    f5 = minf(f * 1.498f, 0.3f);
    for (i = 0; i < n; i++) {
        f32 x, lp, bp, y, dn;
        switch (al) {
        case 0:                                  /* the bass: saw and a narrow pulse, the pick's click */
            x = 0.65f * saw_bl(p0, f) + 0.35f * pulse_bl(p1, f2, 0.3f);
            if (age < 0.012f)
                x += noise_s(&v->u[0]) * 0.5f * sat(age * 1500.0f) * (1.0f - age * 83.0f);
            break;
        case 1:                                  /* single coils, and the twelve-string's octave */
            x = 0.45f * (pulse_bl(p0, f, 0.18f) + pulse_bl(p1, f2, 0.22f)) + 0.35f * saw_bl(p2, minf(f3 * 2.0f, 0.4f));
            break;
        case 2:                                  /* a hot guitar */
            x = 0.55f * saw_bl(p0, f) + 0.4f * pulse_bl(p1, f2, 0.4f);
            break;
        case 3:                                  /* the guitar, and the string the amp feeds */
            x = 0.6f * saw_bl(p0, f) + 0.3f * saw_bl(p1, f2) + fb * tsin(p2 + fbm);
            break;
        case 4:                                  /* four saws, never quite together */
            x = 0.3f * (saw_bl(p0, f) + saw_bl(p1, f2) + saw_bl(p2, f3)
                        + saw_bl(p5, f5));
            break;
        case 5:                                  /* two reeds beating, one above */
            x = 0.42f * (pulse_bl(p0, f, 0.5f) + pulse_bl(p1, f2, 0.34f))
                + 0.25f * pulse_bl(p2, minf(f3 * 2.0f, 0.4f), 0.4f);
            break;
        case 6:                                  /* the tape's strings */
            x = 0.36f * (saw_bl(p0, f) + saw_bl(p1, f2) + saw_bl(p2, f3));
            break;
        default:                                 /* the throat */
            x = 0.8f * pulse_bl(p0, f, 0.12f) + 0.3f * saw_bl(p1, f2) + 0.04f * noise_s(&v->u[0]);
            break;
        }
        dn = dr * (0.4f * tsin(p3) + 0.22f * tsin(p4));                  /* the drone: an octave down and the fifth */
        x += dn * 0.5f;
        if (hiss > 0.0f)
            x += hiss * noise_s(&v->u[0]);
        x = softclip(x * g) * nrm;
        if (al == 7) {
            f32 l2, b2;
            SVF_TICK(sv, v->s, x, lp, bp);
            SVF_TICK(sv2, v->s + 2, x, l2, b2);
            (void)l2;
            y = 0.55f * bp + 0.4f * b2 + 0.08f * x;
        } else {
            SVF_TICK(sv, v->s, x, lp, bp);
            y = lp;
        }
        if (chirp > 0.001f) {
            y += 0.2f * chirp * tsin(v->s[7]);
            v->s[7] += cf;
            cf += dcf;
        }
        out[i] = rail((y + dn * 0.6f) * am * atk * tg * lev);
        am += dam;
        atk += datk;
        tg += dtg;
        p0 += f;            if (p0 >= 1.0f) p0 -= 1.0f;
        p1 += f2;           if (p1 >= 1.0f) p1 -= 1.0f;
        p2 += step2;        if (p2 >= 1.0f) p2 -= 1.0f;
        p3 += f * 0.5f;     if (p3 >= 1.0f) p3 -= 1.0f;
        p4 += f * 1.4983f;  if (p4 >= 1.0f) p4 -= 1.0f;
        if (al == 4) {
            p5 += f5;
            if (p5 >= 1.0f) p5 -= 1.0f;
        }
    }
    v->ph[0] = p0; v->ph[1] = p1; v->ph[2] = p2; v->ph[3] = p3; v->ph[4] = p4; v->ph[5] = p5;
    v->s[7] -= (f32)ifloor(v->s[7]);
}


/* ---- picture ---------------------------------------------------------------------------- */
#define LAMPS 3
static const f32 LX[LAMPS] = {60.0f, 120.0f, 180.0f};

static f32 lit[16], up_t, run_p, run_t, loud;
static int run_n;
static uint32_t seen, run_seen;

static SMALL f32 hr(uint32_t a, uint32_t b)
{
    uint32_t h = a * 374761393u + b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (f32)((h ^ (h >> 16)) & 1023u) * (1.0f / 1023.0f);
}

static SMALL f32 qz(f32 v, f32 q) { return (f32)ifloor(v / q) * q; }

static f32 deck(f32 x)                           /* the footbridge's hump */
{
    f32 u = (x - 120.0f) * (1.0f / 112.0f);
    return 150.0f + 20.0f * u * u;
}

/* the terraces: roofs, chimneys and the windows that the notes light */
static APART void draw_town(void)
{
    static const uint8_t top[8] = {92, 104, 86, 100, 94, 78, 102, 90};
    int i, j;
    for (i = 0; i < 8; i++) {
        f32 x = 8.0f + (f32)i * 28.0f, y = (f32)top[i], p[6];
        g_rect(x + 1.0f, y, 26.0f, 134.0f - y, 0.13f);
        g_line(x + 1.0f, y, x + 27.0f, y, 1.2f, 0.55f);
        g_rect(x + 5.0f, y - 8.0f, 5.0f, 8.0f, 0.3f);
        if (i & 1) {
            p[0] = x + 1.0f; p[1] = y; p[2] = x + 14.0f; p[3] = y - 9.0f; p[4] = x + 27.0f; p[5] = y;
            g_poly(p, 3, 0, 1.2f, 0.55f);
        }
        for (j = 0; j < 2; j++) {
            int k = i + 8 * j;
            g_rect(x + 5.0f, y + 7.0f + 14.0f * (f32)j, 6.0f, 8.0f, 0.24f + 0.72f * lit[k]);
            g_rect(x + 17.0f, y + 7.0f + 14.0f * (f32)j, 6.0f, 8.0f, 0.22f + (hr((uint32_t)k, 3u) > 0.6f ? 0.4f : 0.0f));
        }
    }
}

/* the sign in the sky: one shape for each algorithm, stepped at ten frames a second */
static APART void draw_sign(int style, uint32_t sd, f32 a)
{
    f32 p[40];
    int i;
    switch (style) {
    case 0:                                      /* cobbles: a marching row, one stepping up */
        for (i = 0; i < 6; i++)
            g_rect(22.0f + 18.0f * (f32)i, (int)(sd / 2u % 6u) == i ? 36.0f : 46.0f, 13.0f, 9.0f, a);
        break;
    case 1:                                      /* jangle: twinkles */
        for (i = 0; i < 6; i++) {
            f32 x = 24.0f + 19.0f * (f32)i, y = 30.0f + 26.0f * hr((uint32_t)i, 5u);
            f32 r = 3.0f + 5.0f * hr((sd >> 2) + (uint32_t)i, 7u) * (0.4f + loud);
            g_line(x - r, y, x + r, y, 1.2f, a);
            g_line(x, y - r, x, y + r, 1.2f, a);
        }
        break;
    case 2:                                      /* the spring */
        for (i = 0; i < 20; i++) {
            p[i * 2] = 24.0f + 5.4f * (f32)i;
            p[i * 2 + 1] = 45.0f + ((i & 1) ? 1.0f : -1.0f) * (5.0f + 12.0f * loud * hr(sd, (uint32_t)(i >> 2)));
        }
        g_poly(p, 20, 0, 1.3f, a);
        break;
    case 3:                                      /* the howl: arcs going out */
        for (i = 0; i < 4; i++) {
            f32 r = 10.0f + 22.0f * fractf((f32)sd * 0.05f + 0.25f * (f32)i);
            g_arc(74.0f, 46.0f, r, -0.11f, 0.11f, 1.6f, a * (1.1f - r * 0.022f));
            g_arc(74.0f, 46.0f, r, 0.39f, 0.61f, 1.6f, a * (1.1f - r * 0.022f));
        }
        g_disc(74.0f, 46.0f, 3.0f, a);
        break;
    case 4:                                      /* the swarm: a flock turning */
        for (i = 0; i < 22; i++) {
            f32 t = (f32)sd * 0.012f * (0.6f + hr((uint32_t)i, 11u)) + hr((uint32_t)i, 12u);
            f32 rx = 14.0f + 42.0f * hr((uint32_t)i, 13u);
            g_disc(74.0f + rx * cos_turns(t), 45.0f + 0.35f * rx * sin_turns(t), 1.5f, a);
        }
        break;
    case 5:                                      /* bellows: folds that open and close */
        {
            f32 w = 10.0f + 3.0f * sin_turns((f32)sd * 0.04f);
            for (i = 0; i < 9; i++) {
                f32 x = 74.0f + ((f32)i - 4.0f) * w;
                p[0] = x - w * 0.5f; p[1] = 30.0f; p[2] = x; p[3] = 36.0f; p[4] = x; p[5] = 58.0f; p[6] = x - w * 0.5f; p[7] = 52.0f;
                g_poly(p, 4, 1, 1.0f, a);
            }
        }
        break;
    case 6:                                      /* two tape reels */
        for (i = 0; i < 2; i++) {
            f32 x = i ? 100.0f : 48.0f, t = (f32)sd * 0.025f;
            int j;
            g_ring(x, 44.0f, 17.0f, 1.6f, a);
            g_disc(x, 44.0f, 3.0f, a);
            for (j = 0; j < 3; j++) {
                f32 u = t + (f32)j * 0.3333f;
                g_line(x, 44.0f, x + 15.0f * cos_turns(u), 44.0f + 15.0f * sin_turns(u), 1.0f, a * 0.8f);
            }
        }
        g_line(48.0f, 61.0f, 100.0f, 61.0f, 1.0f, a * 0.7f);
        break;
    default:                                     /* a voice: short bars of talk */
        for (i = 0; i < 14; i++) {
            f32 h = 3.0f + 26.0f * loud * hr(sd >> 1, (uint32_t)i + 30u);
            g_rect(26.0f + 7.0f * (f32)i, 45.0f - h * 0.5f, 4.0f, h, a);
        }
        break;
    }
}

static SMALL void heart(f32 x, f32 y, f32 r, f32 a)
{
    f32 p[6];
    g_disc(x - r * 0.5f, y, r * 0.58f, a);
    g_disc(x + r * 0.5f, y, r * 0.58f, a);
    p[0] = x - r * 1.04f; p[1] = y + r * 0.2f; p[2] = x + r * 1.04f; p[3] = y + r * 0.2f; p[4] = x; p[5] = y + r * 1.3f;
    g_fill(p, 3, a);
}

static SMALL void computer_draw(const Vis *vis)
{
    f32 dt = vis->dt, t = vis->t, dr = vis->k[0], gr = vis->k[1], tm = vis->k[2], hz = vis->k[3];
    f32 p[34], throb, x, y;
    int style = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, j, nr;
    uint32_t sd = (uint32_t)ifloor(t * 10.0f);

    if (vis->fresh) {
        seen = vis->notes;
        run_seen = vis->hand;
        run_n = 0;
        for (i = 0; i < 16; i++)
            lit[i] = 0.0f;
        up_t = loud = 0.0f;
    }
    if (vis->notes != seen) {                    /* a note: its window lights */
        seen = vis->notes;
        lit[(int)vis->last_pitch & 15] = 1.0f;
    }
    if (vis->hand != run_seen) {                 /* (hidden) eight notes, each higher than the last and none late */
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
            eng_cue(CUE_PIP);
        }
    }
    run_t += dt;
    for (i = 0; i < 16; i++)
        lit[i] = maxf(0.0f, lit[i] - dt * 1.6f);
    loud = qz(sat(vis->level * 2.5f), 0.1f);

    g_mode(G_MAX);

    /* the moon, and the drone's rings round it */
    g_disc(194.0f, 42.0f, 12.0f, 0.85f);
    nr = 1 + (int)(dr * 3.99f);
    for (i = 0; i < nr; i++)
        g_ring(194.0f, 42.0f, 18.0f + 7.0f * (f32)i + qz(2.0f * loud * dr, 1.0f), 1.2f, 0.55f - 0.1f * (f32)i);

    draw_sign(style, sd, 0.55f + 0.35f * loud);
    draw_town();

    /* the bridge: the deck, its rail, the lamps that throb with the tremolo */
    for (i = 0; i <= 16; i++) {
        p[i * 2] = 8.0f + 14.0f * (f32)i;
        p[i * 2 + 1] = deck(p[i * 2]);
    }
    g_poly(p, 17, 0, 2.6f, 0.9f);
    for (i = 0; i < 17; i++) {
        x = p[i * 2];
        y = p[i * 2 + 1];
        g_line(x, y - 7.0f, x, y, 1.0f, 0.45f);
        p[i * 2 + 1] = y - 7.0f;
    }
    g_poly(p, 17, 0, 1.0f, 0.55f);
    g_arc(120.0f, 270.0f, 110.0f, 0.667f, 0.833f, 2.0f, 0.5f);          /* the arch under it */

    throb = 1.0f - tm * 0.7f * (0.5f - 0.5f * cos_turns(vis->beat * 2.0f));
    throb = qz(throb, 0.125f);
    for (i = 0; i < LAMPS; i++) {
        y = deck(LX[i]) - 22.0f;
        g_line(LX[i], y, LX[i], y + 22.0f, 1.4f, 0.7f);
        g_disc(LX[i], y, 3.5f, 0.45f + 0.55f * throb);
        g_mode(G_ADD);
        g_glow(LX[i], y, qz(10.0f + 20.0f * hz, 2.0f), 0.1f + 0.25f * throb);
        g_mode(G_MAX);
    }

    /* fog */
    j = (int)(hz * 3.99f);
    for (i = 0; i < j; i++) {
        y = 122.0f + 9.0f * (f32)i;
        x = 20.0f + 40.0f * hr((uint32_t)i, 21u) + qz(8.0f * sin_turns(t * 0.05f + 0.3f * (f32)i), 2.0f);
        g_line(x, y, x + 90.0f + 20.0f * (f32)i, y, 3.0f, 0.22f);
    }

    /* the river: the lamps broken on it, choppier with GRIT */
    g_line(8.0f, 177.0f, 232.0f, 177.0f, 1.0f, 0.35f);
    for (i = 0; i < LAMPS; i++)
        for (j = 0; j < 6; j++) {
            f32 w = 5.0f + 2.0f * (f32)j + 3.0f * loud;
            x = LX[i] + qz((1.0f + 7.0f * gr + 2.0f * loud) * sin_turns(t * 0.25f + 0.21f * (f32)j + 0.37f * (f32)i), 2.0f);
            y = 183.0f + 8.0f * (f32)j;
            g_line(x - w, y, x + w, y, 1.6f, (0.75f - 0.1f * (f32)j) * (0.4f + 0.6f * throb));
        }

    /* rain: GRIT */
    nr = (int)(gr * 26.0f);
    for (i = 0; i < nr; i++) {
        x = 14.0f + 212.0f * hr((uint32_t)i, 41u);
        y = 16.0f + 196.0f * fractf(hr((uint32_t)i, 42u) + (f32)sd * 0.09f);
        g_line(x, y, x - 2.0f, y + 7.0f, 1.0f, 0.5f);
    }

    if (up_t > 0.0f) {                           /* one up: a heart let go from the bridge */
        f32 u = 1.0f - up_t;
        up_t -= dt * 0.4f;
        x = 120.0f + 8.0f * sin_turns(u * 1.5f);
        y = 135.0f - 90.0f * ease_out(u);
        g_line(x, y + 16.0f, x - 4.0f * sin_turns(u * 3.0f), y + 38.0f, 1.0f, sat(up_t * 4.0f) * 0.7f);
        heart(x, y, 13.0f, sat(up_t * 4.0f));
    }
}

const InstDef inst_computer = {
    "LIBERTIES",
    {70, 225, 130},
    {"DRONE", "GRIT", "TREM", "HAZE"},
    {"COBBLE", "JANGLE", "TANK", "HOWL", "SWARM", "BELLOWS", "REELS", "MUTTER"},
    {{50, 50, 30, 50}, 0, {0, 40, 80, 30}, {0, 55, 0, 0}, {22, 3, 12, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.761f,
    computer_block, computer_note, computer_render, 0, computer_draw,
};
