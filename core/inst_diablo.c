/* STAGEDIVE: Turnstile, the hardcore punk band from Baltimore (Time & Space, Glow On, Never Enough): riffs that make the
 * pit move, a groove you can dance to, dreamy synths between the hits, and the crowd on the stage.
 * The lamps on the two amp heads in the picture are the battery (a charge chases along them on USB power).
 * (The file and the symbol keep the slot's old name; the table in synth.c points at them.)
 *
 * Confidence: V = the band or its engineer said it; S = press, gear write-up or Wikipedia; I = inference or my rebuild.
 * No source gives a single synth patch or amp setting, so every waveform, filter and number below is I.
 *
 *   Glow On: produced by Mike Elizondo, synthesizers and drum programming too (S, Wikipedia); Brady Ebert: "our music
 *   is very riff driven", they asked him for "punchy" guitars (V, Guitar World); the rhythm guitars blend a Mesa Dual
 *   Rectifier and a 5150 (S, Guitar World); cowbell and layered handclaps on one track (S). The cover is a pink sky of
 *   clouds (S, reviews). D standard tuning comes only from tone-guide sites (not used as a setting).
 *   Time & Space: produced by Will Yip at Studio 4 (S).
 *   Never Enough: produced by Brendan Yates (voice, synth, keys), additional production by Will Yip (S, Wikipedia);
 *   opens on wistful synths (S, a review); the cover is a washed-out double rainbow on a blue sky (S, reviews).
 *   Gear (S, Mixdown "Gear Rundown"): McCrory's Boss CH-1 Super Chorus; Franz Lyons' Precision basses and a Darkglass
 *   B7K; Daniel Fang's Ludwig kit, 24" kick, LP cowbell and Roland SPD-SX pad; Yates' Fender Rhodes at the Tiny Desk.
 *   Yates was a drummer (Trapped Under Ice) before he sang (S, Wikipedia).
 *
 *   Sources: guitarworld.com/features/turnstile-glow-on; mixdownmag.com.au/features/gear-rundown-turnstile;
 *   en.wikipedia.org/wiki/Glow_On, /Never_Enough_(Turnstile_album), /Brendan_Yates, /Time_%26_Space_(Turnstile_album)
 *   (the last and the reviews of the covers and the synths read as search summaries only).
 *
 *   K1 DRIVE  the gain stage (capped by pitch so it does not alias)         the amp stacks throw bigger shock lines
 *   K2 GLOW   filter opening, ring and shimmer: from the pit to the dream    clouds swell and the double rainbow lights up
 *   K3 PUNCH  attack: pick, scoop, palm mute, shorter hits                    the crowd jumps higher, the diver flies higher
 *   K4 CROWD  unison, doubled voices and layers                               more heads and arms in the pit
 *
 *   CHUG    D standard spirit: a down-octave power chord, two tracked guitars, palm muted with PUNCH (I)
 *   GANG    the whole room shouting one word: saws through two moving formants, a scoop up into the note (I)
 *   HAZE    the dream between the songs: a slow detuned pad with a high shimmer (I)
 *   SWELL   the organ-like synth that opens Never Enough, drawbars swelling with a slow rotor (S idea, I patch)
 *   BOUNCE  the groove: a Precision bass into a driven preamp, the low end kept clean under the grit (S gear, I patch)
 *   STOMP   a hit kit across the keys: C kick, C# and A# cowbell, D snare, D# claps, E F G A toms, F# G# hats,
 *           B crash (cowbell and claps S, sounds I); its picture puts that kit on the stage, each piece moving
 *           when it is struck
 *   GLINT   a bright chorused lead, the Super Chorus on a guitar line (S gear, I patch)
 *   TINE    an electric piano with a barking tine, after the Rhodes at the Tiny Desk (S gear, I patch)
 * The ink is the pink of that sky. No logo, cover art, likeness or words from any record.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[8] = {0.33f, 0.444f, 0.315f, 0.303f, 0.66f, 0.66f, 0.387f, 0.40f};

/* which piece of the kit each of the twelve keys is */
enum { D_KICK, D_BELL, D_SNARE, D_CLAP, D_TOM, D_HAT, D_OPEN, D_CRASH };
static const uint8_t KIT[12] = {D_KICK, D_BELL, D_SNARE, D_CLAP, D_TOM, D_TOM, D_HAT, D_TOM, D_OPEN, D_TOM, D_BELL, D_CRASH};
static const f32 TOMHZ[12] = {0, 0, 0, 0, 82.0f, 98.0f, 0, 123.0f, 0, 165.0f, 0, 0};
static const f32 DRUMLEV[8] = {1.0f, 0.8f, 0.9f, 1.3f, 0.9f, 0.7f, 0.6f, 0.6f};

static void diablo_block(const Blk *b) { (void)b; }

static void diablo_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    if (!v->u[0]) v->u[0] = 0x7A57113u + v->idx * 7919u;
    if (v->env < 0.001f) {
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        for (i = 0; i < 6; i++) v->s[i] = 0.0f;
        v->ph[1] = v->r1;                        /* the doubled voices do not start together */
        v->ph[2] = v->r2;
    }
}

/* one hit of the kit, n samples; the envelopes are read from the note's age, the decays run linearly across the block */
static APART void stomp(Voice *v, const Blk *b, f32 *out, int n)
{
    f32 dr = b->k[0], gl = b->k[1], pu = b->k[2], cr = b->k[3], age = v->age, isr = b->isr;
    int key = v->note % 12, kind = KIT[key], i;
    f32 tune = exp2fx((v->pitch + b->bend - 60.0f - (f32)key) * (1.0f / 48.0f));    /* an octave up: a quarter higher */
    f32 rate, am, am1, click, f1 = 0.0f, f2 = 0.0f, g = 2.0f + 5.0f * dr * dr, nrm, lev = LEVEL[5] * DRUMLEV[kind];
    f32 nz_amt = 0.0f, tone_amt = 0.0f, fc = 1000.0f, q = 0.7f, t;
    Svf sv;
    nrm = lev / (1.0f + 0.05f * (g - 2.0f));
    switch (kind) {
    case D_KICK:  rate = 5.0f + 6.0f * pu;  f1 = (48.0f + 130.0f * exp2fx(-age * (25.0f + 30.0f * pu))) * tune;
                  tone_amt = 1.4f; nz_amt = 0.6f * pu * exp2fx(-age * 250.0f); fc = 3000.0f + 4000.0f * gl; break;
    case D_SNARE: rate = 7.0f + 6.0f * pu;  f1 = (185.0f + 60.0f * exp2fx(-age * 60.0f)) * tune; f2 = 330.0f * tune;
                  tone_amt = 0.6f * exp2fx(-age * 12.0f); nz_amt = 1.2f; fc = 1800.0f + 3200.0f * gl; q = 0.8f; break;
    case D_TOM:   rate = 4.0f + 4.5f * pu;  f1 = TOMHZ[key] * tune * (1.0f + 0.7f * exp2fx(-age * 25.0f)); f2 = f1 * 1.51f;
                  tone_amt = 1.2f; nz_amt = 0.35f * exp2fx(-age * 40.0f); fc = 900.0f + 2500.0f * gl; break;
    case D_HAT:   rate = 32.0f + 30.0f * pu; nz_amt = 1.0f; fc = (6000.0f + 3000.0f * gl) * tune; q = 0.9f; break;
    case D_OPEN:  rate = 5.0f + 5.0f * pu;   nz_amt = 0.9f; fc = (5500.0f + 3000.0f * gl) * tune; q = 0.9f; break;
    case D_CRASH: rate = 2.6f - 1.2f * gl;   nz_amt = 0.9f; fc = (3500.0f + 3000.0f * gl) * tune; q = 0.6f; break;
    case D_BELL:  rate = 9.0f + 6.0f * pu - 4.0f * gl; f1 = 560.0f * tune * (key == 10 ? 1.26f : 1.0f); f2 = f1 * 1.508f;
                  tone_amt = 0.8f; fc = f1 * 1.6f; q = 2.0f + 2.0f * gl; break;
    default:      rate = 14.0f - 7.0f * gl;  nz_amt = 1.6f; fc = 1250.0f * tune; q = 1.6f; break;    /* claps */
    }
    f1 = minf(f1 * isr, 0.25f);
    f2 = minf(f2 * isr, 0.25f);
    am = exp2fx(-age * rate);
    am1 = exp2fx(-(age + (f32)n * isr) * rate);
    am1 = (am1 - am) / (f32)n;
    click = kind == D_CLAP ? 0.0f : exp2fx(-age * 300.0f) * pu * 0.6f;
    if (kind == D_CLAP && age < 0.012f * (1.0f + 2.0f * cr) && fractf(age * 85.0f) > 0.45f)
        nz_amt = 0.15f;                          /* the hands of a crowd do not land together */
    svf_set(&sv, fc, q, isr);
    for (i = 0; i < n; i++) {
        f32 nz = noise_s(&v->u[0]), lp, bp, x;
        SVF_TICK(sv, v->s, nz + 1e-18f, lp, bp);
        t = nz - sv.k * bp - lp;                 /* high pass */
        switch (kind) {
        case D_KICK:
            x = tone_amt * tsin(v->ph[0]) + nz_amt * lp + click * nz;
            break;
        case D_SNARE:
            x = tone_amt * (tsin(v->ph[0]) + 0.5f * tsin(v->ph[1])) + nz_amt * bp * sv.k + click * nz;
            break;
        case D_TOM:
            x = tone_amt * (tsin(v->ph[0]) + 0.25f * (1.0f + cr) * tsin(v->ph[1])) + nz_amt * lp + click * nz;
            break;
        case D_BELL: {
            f32 p = pulse_bl(v->ph[0], f1, 0.5f) + pulse_bl(v->ph[1], f2, 0.5f);
            SVF_TICK(sv, v->s + 2, p, lp, bp);
            x = tone_amt * bp * sv.k + click * nz;
            break;
        }
        case D_CLAP:
            x = nz_amt * bp * sv.k;
            break;
        default:
            x = nz_amt * t + click * nz;
            break;
        }
        x = softclip(x * g);
        out[i] = x * am * nrm;
        am += am1;
        v->ph[0] += f1; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
        v->ph[1] += f2; if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
    }
}

static void diablo_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int al = b->algo, i;
    f32 dr = b->k[0], gl = b->k[1], pu = b->k[2], cr = b->k[3], age = v->age, isr = b->isr;
    f32 vl = (f32)v->vel * (1.0f / 127.0f);
    f32 pitch = v->pitch + b->bend, f, f1, f2, f3, f4 = 0.0f, det, am, am1, g, nrm, cap, fc = 3000.0f, q = 0.7f;
    f32 a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, idx = 0.0f, next;
    Svf s1, s2;

    if (al == 5) {
        stomp(v, b, out, n);
        return;
    }
    if (al == 1)
        pitch -= (0.5f + 3.5f * pu) * exp2fx(-age * 22.0f);                        /* the shout scoops up into its note */
    else if (al == 4)
        pitch += 5.0f * pu * exp2fx(-age * 45.0f);                                 /* the string slapped sharp */
    if (al == 0 || al == 4)
        pitch -= 12.0f;
    f = minf(mtof(pitch) * isr, 0.22f);
    det = 0.002f + 0.012f * cr;
    cap = minf(1.0f, 0.012f / f);                                                  /* less gain up high */
    g = 1.0f + 14.0f * dr * dr * cap * (0.5f + 0.5f * vl);
    am = 1.0f;
    am1 = 1.0f;
    next = age + (f32)n * isr;

    switch (al) {
    case 0:                                      /* CHUG: root, fifth, octave, and the second guitar */
        f1 = f; f2 = f * 1.4983f * (1.0f + det * 0.3f); f3 = minf(f * 2.0f * (1.0f - det * 0.3f), 0.45f);
        f4 = f * (1.0f + det);
        g = 2.0f + 22.0f * dr * cap;
        fc = (1500.0f + 2600.0f * gl) * (0.6f + 0.4f * vl) * exp2fx(2.0f * pu * exp2fx(-age * 30.0f) - 1.2f * pu * sat(age * 7.0f));
        q = 0.9f + 1.2f * gl;
        a1 = 0.35f * cr;
        am = (0.75f + 0.55f * pu) * (1.0f - 0.7f * pu * (1.0f - exp2fx(-age * (4.0f + 10.0f * pu))));
        am1 = (0.75f + 0.55f * pu) * (1.0f - 0.7f * pu * (1.0f - exp2fx(-next * (4.0f + 10.0f * pu))));
        a2 = (0.1f + 0.9f * pu) * exp2fx(-age * 120.0f);                           /* the pick */
        break;
    case 1: {                                    /* GANG */
        f32 w = smooth01(age * (3.0f + 6.0f * pu));
        f1 = f; f2 = f * (1.0f + det * 2.0f); f3 = f * 0.5f * (1.0f - det);
        a1 = 0.15f + 0.75f * cr;                 /* the low voices joining in */
        a2 = 0.05f + 0.15f * pu * exp2fx(-age * 14.0f);                            /* breath */
        a3 = gl;
        fc = lerpf(800.0f, 520.0f, w) * (1.0f + 0.25f * gl);
        q = 4.0f + 3.0f * gl;
        g = 1.0f + 6.0f * dr * cap;
        am = 0.82f + 0.18f * exp2fx(-age * 6.0f) + 0.4f * pu * exp2fx(-age * 18.0f);
        am1 = 0.82f + 0.18f * exp2fx(-next * 6.0f) + 0.4f * pu * exp2fx(-next * 18.0f);
        break;
    }
    case 2: {                                    /* HAZE */
        f32 m = tsin(age * 0.6f + v->r1), m2 = tsin(age * 0.43f + v->r2), at = 5.0f + 30.0f * pu * pu;
        f1 = f * (1.0f + det * (0.6f + 0.4f * m)); f2 = f * (1.0f - det * (0.6f + 0.4f * m2)); f3 = f * 0.5f;
        f4 = minf(f * 2.0f * (1.0f + 0.003f * m), 0.45f);
        a1 = gl * 0.5f;                          /* shimmer */
        a2 = 0.25f + 0.4f * cr;
        fc = (500.0f + 3800.0f * gl) * exp2fx(0.6f * m + 2.0f * pu * exp2fx(-age * 7.0f));
        q = 0.8f + gl;
        g = 1.0f + 4.0f * dr * cap;
        am = 1.0f - exp2fx(-(age + 0.01f) * at);
        am1 = 1.0f - exp2fx(-(next + 0.01f) * at);
        break;
    }
    case 3: {                                    /* SWELL */
        f32 rot = tsin(age * (0.8f + 4.5f * cr) + v->r1), at = 3.0f + 40.0f * pu;
        f1 = f * (1.0f + 0.0035f * rot * (0.3f + cr)); f2 = minf(f * 2.0f, 0.45f); f3 = minf(f * 2.9966f, 0.45f);
        f4 = f * (1.0f - det);
        a1 = f < 0.11f ? 0.15f + 0.5f * gl : 0.0f;                                 /* the upper drawbars, not past Nyquist */
        a2 = 0.08f + 0.35f * gl;
        a3 = 0.6f * pu * exp2fx(-age * 25.0f);                                     /* key percussion */
        fc = 1400.0f + 6000.0f * gl;
        g = 1.0f + 5.0f * dr * cap;
        am = (1.0f - 0.8f * exp2fx(-age * at)) * (1.0f + 0.12f * cr * rot);
        am1 = (1.0f - 0.8f * exp2fx(-next * at)) * (1.0f + 0.12f * cr * rot);
        break;
    }
    case 4:                                      /* BOUNCE */
        f1 = f; f2 = f; f3 = minf(f * 2.0f * (1.0f + det), 0.45f);
        a1 = 0.4f * cr;
        fc = (220.0f + 700.0f * gl + mtof(pitch)) * exp2fx((1.0f + 3.0f * pu) * exp2fx(-age * 11.0f));
        q = 0.9f + 2.5f * gl;
        g = 1.0f + 10.0f * dr * cap;
        am = 0.55f + 0.45f * exp2fx(-age * (3.0f + 6.0f * pu)) + 0.5f * pu * exp2fx(-age * 30.0f);
        am1 = 0.55f + 0.45f * exp2fx(-next * (3.0f + 6.0f * pu)) + 0.5f * pu * exp2fx(-next * 30.0f);
        break;
    case 6: {                                    /* GLINT */
        f32 m = tsin(age * 0.9f + v->r1), m2 = tsin(age * 1.37f + v->r2), d = 0.003f + 0.009f * cr;
        f1 = f; f2 = minf(f * (1.0f + d * (1.0f + 0.7f * m)), 0.45f); f3 = f * (1.0f - d * (1.0f + 0.7f * m2));
        f4 = minf(f * 2.0f, 0.45f);
        a1 = 0.35f * cr * sat((0.12f - f) * 20.0f);
        fc = (1300.0f + 6500.0f * gl) * exp2fx(1.8f * pu * exp2fx(-age * 12.0f)) * (0.7f + 0.3f * vl);
        q = 0.9f + 1.4f * gl;
        g = 1.0f + 8.0f * dr * cap;
        am = 0.75f + 0.25f * exp2fx(-age * 8.0f) + 0.35f * pu * exp2fx(-age * 20.0f);
        am1 = 0.75f + 0.25f * exp2fx(-next * 8.0f) + 0.35f * pu * exp2fx(-next * 20.0f);
        break;
    }
    default:                                     /* TINE */
        f1 = f; f2 = f; f3 = minf(f * 7.0f, 0.45f); f4 = f * (1.0f + 0.3f * det);
        /* the bark's index, held where its sidebands stay under Nyquist */
        idx = (0.08f + 0.22f * dr + 0.15f * pu * exp2fx(-age * 14.0f)) * (0.4f + 0.6f * vl) * (0.45f + 0.55f * exp2fx(-age * 3.0f));
        idx *= minf(1.0f, 0.025f / f);
        a1 = f * 7.0f < 0.4f ? (0.08f + 0.3f * pu) * exp2fx(-age * 18.0f) : 0.0f;   /* the tine's ping */
        a2 = 0.5f * cr;
        a3 = 0.25f * cr * tsin(age * 4.5f + v->r1);                                /* the suitcase's tremolo */
        fc = 1800.0f + 6500.0f * gl;
        g = 1.0f + 3.0f * dr * cap;
        am = exp2fx(-age * (1.6f - 1.3f * gl)) * (1.0f + a3);
        am1 = exp2fx(-next * (1.6f - 1.3f * gl)) * (1.0f + a3);
        break;
    }
    am1 = (am1 - am) / (f32)n;
    nrm = LEVEL[al] / (1.0f + 0.12f * (g - 1.0f));
    if (al == 0)
        nrm = LEVEL[0] / (1.0f + 0.012f * (g - 2.0f));
    else if (al == 4)
        nrm = LEVEL[4] / (1.0f + 0.04f * (g - 1.0f));                              /* the clean low end stays */
    svf_set(&s1, fc, q, isr);
    if (al == 0)
        svf_set(&s2, 180.0f + 1.2f * mtof(pitch), 0.7f, isr);
    else if (al == 1) {
        f32 w = smooth01(age * (3.0f + 6.0f * pu));
        svf_set(&s2, lerpf(1150.0f, 2100.0f, w) * (1.0f + 0.3f * gl), q, isr);
    } else
        s2 = s1;

    for (i = 0; i < n; i++) {
        f32 x, y, lp, bp, l2, b2;
        switch (al) {
        case 0:
            x = 0.45f * saw_bl(v->ph[0], f1) + 0.35f * saw_bl(v->ph[1], f2) + 0.2f * saw_bl(v->ph[2], f3)
                + a1 * saw_bl(v->ph[3], f4);
            x = softclip(x * g + a2 * noise_s(&v->u[0]));
            SVF_TICK(s1, v->s, x, lp, bp);       /* the cabinet */
            SVF_TICK(s2, v->s + 2, lp, l2, b2);
            y = lp - 0.55f * l2;                 /* and its low end thinned a little */
            break;
        case 1:
            x = 0.5f * (saw_bl(v->ph[0], f1) + saw_bl(v->ph[1], f2)) + a1 * saw_bl(v->ph[2], f3) + a2 * noise_s(&v->u[0]);
            x = softclip(x * g);
            SVF_TICK(s1, v->s, x, lp, bp);
            SVF_TICK(s2, v->s + 2, x, l2, b2);
            y = 2.2f * bp * s1.k + (1.4f + 0.8f * a3) * b2 * s2.k + 0.18f * x;
            break;
        case 2:
            x = 0.34f * (saw_bl(v->ph[0], f1) + saw_bl(v->ph[1], f2)) + a2 * (pulse_bl(v->ph[2], f3, 0.5f));
            x = softclip(x * g);
            SVF_TICK(s1, v->s, x, lp, bp);
            y = lp + a1 * tsin(v->ph[3]);
            break;
        case 3:
            x = 0.55f * tsin(v->ph[0]) + 0.3f * tsin(v->ph[1]) + a1 * 0.5f * tsin(v->ph[2])
                + a2 * tsin(v->ph[0] * 4.0f) * (f < 0.1f ? 1.0f : 0.0f) + 0.3f * tsin(v->ph[3]) + a3 * tsin(v->ph[1]);
            x = softclip(x * g);
            SVF_TICK(s1, v->s, x, lp, bp);
            y = lp;
            break;
        case 4: {
            f32 top = softclip((saw_bl(v->ph[0], f1) + a1 * saw_bl(v->ph[2], f3)) * g);
            SVF_TICK(s1, v->s, top, lp, bp);
            y = 0.55f * lp + 0.7f * tsin(v->ph[1]);                                /* the clean low end */
            break;
        }
        case 6:
            x = 0.3f * (saw_bl(v->ph[0], f1) + pulse_bl(v->ph[1], f2, 0.35f) + saw_bl(v->ph[2], f3))
                + a1 * pulse_bl(v->ph[3], f4, 0.5f);
            x = softclip(x * g);
            SVF_TICK(s1, v->s, x, lp, bp);
            y = lp;
            break;
        default:
            x = tsin(v->ph[0] + idx * tsin(v->ph[1])) + a2 * tsin(v->ph[3]) + a1 * tsin(v->ph[2]);
            x = softclip(x * 0.7f * g);
            SVF_TICK(s1, v->s, x, lp, bp);
            y = lp;
            break;
        }
        (void)bp;
        out[i] = y * am * nrm;
        am += am1;
        v->ph[0] += f1; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
        v->ph[1] += f2; if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
        v->ph[2] += f3; if (v->ph[2] >= 1.0f) v->ph[2] -= 1.0f;
        v->ph[3] += f4; if (v->ph[3] >= 1.0f) v->ph[3] -= 1.0f;
    }
}

/* ---- picture ---------------------------------------------------------------------------- */
static f32 jump, jv, dive, lev_s, hit;
static int dive_dir;
static uint32_t seen_n;

/* STOMP's kit on the stage: a flash per piece (the velocity's size, running down to 0) */
enum { P_KICK, P_BELL, P_SNARE, P_CLAP, P_TOM_E, P_TOM_F, P_TOM_G, P_TOM_A, P_HAT, P_OPEN, P_CRASH, NPIECE };
static const uint8_t PIECE[12] = {P_KICK, P_BELL, P_SNARE, P_CLAP, P_TOM_E, P_TOM_F, P_HAT, P_TOM_G, P_OPEN, P_TOM_A, P_BELL, P_CRASH};
static const f32 FALL[NPIECE] = {3.5f, 3.0f, 4.0f, 3.5f, 3.5f, 3.5f, 3.5f, 3.5f, 6.0f, 1.8f, 1.1f};   /* per second */
static f32 pe[NPIECE];
static uint32_t seen_serial[NVOICE];

/* a soft cloud: a flat bank of puffs */
static APART void cloud(f32 x, f32 y, f32 r, f32 a)
{
    g_disc(x, y - r * 0.35f, r, a);
    g_disc(x - r * 1.1f, y + r * 0.1f, r * 0.7f, a);
    g_disc(x + r * 1.1f, y, r * 0.75f, a);
    g_rect(x - r * 1.7f, y + r * 0.15f, r * 3.45f, r * 0.55f, a);
}

/* one of the pit: head, shoulders, two arms up */
static APART void punk(f32 x, f32 y, f32 up, f32 a)
{
    g_disc(x, y, 6.0f, a);
    g_ellipse(x, y + 14.0f, 9.0f, 8.0f, 0.0f, a);
    g_line(x - 7.0f, y + 10.0f, x - 11.0f, y - up, 2.5f, a);
    g_line(x + 7.0f, y + 10.0f, x + 10.0f, y - 8.0f + 0.5f * up, 2.5f, a);
}

/* the diver: flat out, arms forward, turned a little as it goes */
static APART void diver(f32 x, f32 y, f32 dir, f32 tilt)
{
    f32 cx = 15.0f * dir, cy = 15.0f * tilt * dir;
    g_line(x - cx, y - cy, x + cx * 0.4f, y + cy * 0.4f, 8.0f, 1.0f);              /* body */
    g_disc(x + cx, y + cy - 2.0f, 6.0f, 1.0f);
    g_line(x + cx * 0.5f, y + cy * 0.5f, x + cx * 2.0f, y + cy - 10.0f, 2.5f, 1.0f);
    g_line(x + cx * 0.4f, y + cy * 0.4f, x + cx * 1.7f, y + cy + 8.0f, 2.5f, 1.0f);
    g_line(x - cx, y - cy, x - cx * 2.1f, y - cy - 8.0f, 3.0f, 1.0f);
    g_line(x - cx, y - cy, x - cx * 2.0f, y - cy + 7.0f, 3.0f, 1.0f);
}

/* what each algorithm hangs in the sky, at the top left */
static APART void sign(int al, f32 tq, f32 lev)
{
    f32 p[14];
    int i;
    switch (al) {
    case 0:                                      /* CHUG: a bolt */
        p[0] = 40.0f; p[1] = 14.0f; p[2] = 24.0f; p[3] = 38.0f; p[4] = 36.0f; p[5] = 38.0f; p[6] = 26.0f; p[7] = 60.0f;
        g_poly(p, 4, 0, 4.0f, 0.95f);
        break;
    case 1:                                      /* GANG: shout lines */
        for (i = 0; i < 5; i++) {
            f32 a = -0.22f + 0.11f * (f32)i, r = 30.0f + 8.0f * lev;
            g_line(22.0f + 12.0f * cos_turns(a), 40.0f + 12.0f * sin_turns(a), 22.0f + r * cos_turns(a), 40.0f + r * sin_turns(a), 3.0f, 0.95f);
        }
        break;
    case 2:                                      /* HAZE: a ringed moon */
        g_ring(34.0f, 36.0f, 17.0f, 1.5f, 0.6f);
        g_disc(34.0f, 36.0f, 10.0f, 0.9f);
        break;
    case 3:                                      /* SWELL: pipes */
        for (i = 0; i < 5; i++)
            g_rect(18.0f + 9.0f * (f32)i, 58.0f - 14.0f - 7.0f * (f32)(i < 3 ? i : 4 - i), 6.0f, 14.0f + 7.0f * (f32)(i < 3 ? i : 4 - i), 0.9f);
        break;
    case 4:                                      /* BOUNCE: a ball and its hops */
        for (i = 0; i < 3; i++)
            g_arc(22.0f + 16.0f * (f32)i, 50.0f - 4.0f * (f32)i, 8.0f, 0.5f, 1.0f, 1.5f, 0.7f);
        g_disc(62.0f, 34.0f - 8.0f * lev, 6.0f, 0.95f);
        break;
    case 5:                                      /* STOMP: a kick drum and a stick */
        g_ring(34.0f, 42.0f, 18.0f, 3.0f, 0.95f);
        g_disc(34.0f, 42.0f, 4.0f + 6.0f * lev, 0.8f);
        g_line(46.0f, 16.0f, 62.0f, 34.0f, 3.0f, 0.9f);
        break;
    case 6:                                      /* GLINT: sparks */
        for (i = 0; i < 3; i++) {
            f32 x = 22.0f + 18.0f * (f32)i, y = 26.0f + 20.0f * (f32)(i & 1), r = 5.0f + 4.0f * absf(sin_turns(tq * 0.3f + 0.3f * (f32)i));
            g_line(x - r, y, x + r, y, 1.5f, 0.95f);
            g_line(x, y - r, x, y + r, 1.5f, 0.95f);
        }
        break;
    default:                                     /* TINE: a tuning fork */
        g_line(26.0f, 14.0f, 26.0f, 42.0f, 3.0f, 0.95f);
        g_line(40.0f, 14.0f, 40.0f, 42.0f, 3.0f, 0.95f);
        g_arc(33.0f, 42.0f, 7.0f, 0.0f, 0.5f, 3.0f, 0.95f);
        g_line(33.0f, 49.0f, 33.0f, 64.0f, 3.0f, 0.95f);
        break;
    }
}

/* the battery: the lamps on the two amp heads, three a side; on USB power a charge chases along them */
static APART void heads_batt(const Vis *vis)
{
    f32 br, n, x, lit;
    int i, j, run;
    if (vis->batt < 0.0f) return;
    br = batt_blink(vis);
    n = 3.0f * sat(vis->batt);
    run = (int)(vis->t * 4.0f) % 3;
    for (i = 0; i < 2; i++) {
        x = i ? 208.0f : 6.0f;
        g_mode(G_PAINT);
        g_rect(x, 113.0f, 26.0f, 15.0f, 0.0f);
        g_mode(G_MAX);
        g_rect(x, 113.0f, 26.0f, 15.0f, 0.16f);
        g_line(x + 1.0f, 114.0f, x + 25.0f, 114.0f, 1.2f, 0.55f);
        for (j = 0; j < 3; j++) {
            lit = sat(n - (f32)j);
            if (j == 0) lit = maxf(lit, 0.5f);       /* (the last lamp: it blinks when low) */
            lit = (0.12f + 0.88f * lit) * br;
            if (vis->batt_usb && j == run) lit = n - (f32)j > 0.5f ? 0.3f : 1.0f;
            g_disc(x + 5.0f + 8.0f * (f32)j, 121.0f, 3.2f, lit);
            g_ring(x + 5.0f + 8.0f * (f32)j, 121.0f, 3.6f, 1.0f, 0.4f);
        }
    }
}

/* a stick coming down on (x, y) from the side dir: it lands with the hit and lifts as the flash runs down */
static APART void stick(f32 x, f32 y, f32 dir, f32 e)
{
    f32 tx, ty;
    if (e < 0.05f) return;
    tx = x + dir * 8.0f * (1.0f - e);
    ty = y - 14.0f * (1.0f - e);
    g_line(tx, ty, tx + dir * 17.0f, ty - 17.0f, 2.5f, 1.0f);
    g_disc(tx, ty, 2.5f, 1.0f);
    if (e > 0.45f) {                             /* the strike */
        f32 r = 6.0f + 9.0f * e;
        g_line(x - r, y - 3.0f, x - r - 6.0f, y - 7.0f, 2.0f, e);
        g_line(x - dir * 2.0f, y - r, x - dir * 4.0f, y - r - 7.0f, 2.0f, e);
    }
}

/* a snare or a tom: the head gives under the stick and lights; legs to the floor when legs > 0 */
static APART void drum(f32 x, f32 y, f32 rx, f32 h, f32 legs, f32 dir, f32 e)
{
    f32 ry = rx * 0.34f, dip = 5.0f * e;
    g_line(x - rx, y, x - rx, y + h, 2.0f, 0.75f);
    g_line(x + rx, y, x + rx, y + h, 2.0f, 0.75f);
    g_arc(x, y + h - rx + ry, rx * 1.05f, 0.20f, 0.30f, 2.0f, 0.7f);
    g_line(x - rx, y + h, x - rx * 0.6f, y + h + ry * 0.8f, 2.0f, 0.7f);
    g_line(x + rx, y + h, x + rx * 0.6f, y + h + ry * 0.8f, 2.0f, 0.7f);
    if (e > 0.02f)
        g_ellipse(x, y + dip * 0.6f, rx - 2.0f, ry - 1.0f, 0.0f, 0.25f + 0.75f * e);
    g_ellipse(x, y, rx, ry, 2.0f, 0.95f);
    if (legs > 0.0f) {
        g_line(x - rx * 0.7f, y + h + 2.0f, x - rx, y + h + legs, 1.5f, 0.55f);
        g_line(x + rx * 0.7f, y + h + 2.0f, x + rx, y + h + legs, 1.5f, 0.55f);
    }
    stick(x, y + dip * 0.6f, dir, e);
}

/* a cymbal seen edge on: half-length r, its middle at (x, y), lean in pixels at the ends */
static APART void cymbal(f32 x, f32 y, f32 r, f32 lean, f32 a)
{
    f32 p[6];
    p[0] = x - r; p[1] = y - lean; p[2] = x; p[3] = y - 6.0f; p[4] = x + r; p[5] = y + lean;
    g_fill(p, 3, a);
    g_line(p[0], p[1], p[4], p[5], 2.0f, minf(1.0f, a + 0.3f));
}

/* two hands meeting over the pit: together on the hit, apart as it dies */
static APART void clap(f32 x, f32 y, f32 e)
{
    f32 gap = 4.0f + 12.0f * (1.0f - e), a = minf(1.0f, 0.35f + e);
    int s, i;
    for (s = -1; s <= 1; s += 2) {
        f32 hx = x + (f32)s * gap;
        g_line(hx + (f32)s * 9.0f, y + 20.0f, hx + (f32)s * 2.0f, y + 6.0f, 3.0f, a);    /* the forearm */
        g_ellipse(hx, y, 4.0f, 8.0f, 0.0f, a);                                           /* the palm */
        g_line(hx + (f32)s * 3.0f, y + 2.0f, hx + (f32)s * 8.0f, y - 4.0f, 2.5f, a);     /* the thumb */
    }
    if (e > 0.35f)                               /* the burst */
        for (i = 0; i < 5; i++) {
            f32 t = 0.60f + 0.075f * (f32)i, r0 = 14.0f, r1 = 15.0f + 11.0f * e;
            g_line(x + r0 * cos_turns(t), y + r0 * sin_turns(t), x + r1 * cos_turns(t), y + r1 * sin_turns(t), 2.0f, e);
        }
}

/* STOMP: the kit on the stage, behind the pit */
static APART void kit(f32 t)
{
    f32 e, x, y, w, p[8];
    int i;

    g_line(32.0f, 193.0f, 208.0f, 193.0f, 2.0f, 0.4f);                             /* the drum riser */

    /* the crash, high on the right: it tips far over and rocks, with a glint on its edge */
    e = pe[P_CRASH];
    w = 14.0f * e * cos_turns((1.0f - e) * 4.5f);
    g_line(188.0f, 96.0f, 196.0f, 176.0f, 2.0f, 0.5f);
    cymbal(186.0f, 94.0f, 27.0f, 3.0f + w, 0.4f + 0.6f * e);
    if (e > 0.3f) {
        f32 r = 4.0f + 8.0f * e;
        x = 213.0f; y = 94.0f + 3.0f + w;
        g_line(x - r, y, x + r, y, 1.5f, 1.0f);
        g_line(x, y - r, x, y + r, 1.5f, 1.0f);
        g_arc(186.0f, 94.0f, 34.0f, 0.62f, 0.88f, 2.0f, e * 0.8f);
    }

    /* the hats: closed, they chick shut; open, the top one lifts and shimmers */
    {
        f32 c = pe[P_HAT], o = pe[P_OPEN], gap = 6.0f, lean = 0.0f;
        if (c > 0.0f) gap = 6.0f - 5.0f * minf(1.0f, c * 1.6f);
        if (o > 0.0f) { gap = 6.0f + 13.0f * o; lean = 6.0f * o * sin_turns(t * 9.0f); }
        e = maxf(c, o);
        g_line(48.0f, 130.0f, 48.0f, 180.0f, 2.0f, 0.55f);
        g_line(48.0f, 176.0f, 38.0f, 188.0f, 2.0f, 0.55f);
        g_line(48.0f, 176.0f, 58.0f, 188.0f, 2.0f, 0.55f);
        cymbal(48.0f, 134.0f, 19.0f, 0.0f, 0.4f + 0.6f * e);
        g_line(29.0f, 134.0f - gap - lean, 67.0f, 134.0f - gap + lean, 3.0f, 0.6f + 0.4f * e);
        g_line(48.0f, 134.0f - gap, 48.0f, 120.0f - gap, 2.0f, 0.55f);
        if (c > 0.4f) {                          /* the chick */
            g_line(24.0f, 128.0f, 17.0f, 124.0f, 2.0f, c);
            g_line(72.0f, 128.0f, 79.0f, 124.0f, 2.0f, c);
            stick(58.0f, 134.0f - gap, 1.0f, c);
        }
        if (o > 0.15f)
            for (i = 0; i < 3; i++) {            /* the wash */
                f32 r = 24.0f + 7.0f * (f32)i;
                g_arc(48.0f, 130.0f, r, 0.68f, 0.82f, 1.5f, o * (1.0f - 0.25f * (f32)i));
            }
    }

    /* the toms, A highest to E on the floor */
    drum(92.0f, 120.0f, 14.0f, 10.0f, 0.0f, -1.0f, pe[P_TOM_A]);
    drum(150.0f, 120.0f, 14.0f, 10.0f, 0.0f, 1.0f, pe[P_TOM_G]);
    drum(178.0f, 143.0f, 14.0f, 11.0f, 0.0f, 1.0f, pe[P_TOM_F]);
    drum(174.0f, 170.0f, 17.0f, 17.0f, 8.0f, 1.0f, pe[P_TOM_E]);
    drum(70.0f, 162.0f, 18.0f, 10.0f, 20.0f, -1.0f, pe[P_SNARE]);

    /* the kick: the front head bulges, the beater swings into it from below */
    e = pe[P_KICK];
    w = minf(1.0f, e * 1.4f);
    g_ring(120.0f, 160.0f, 29.0f + 4.0f * e, 3.0f, 0.95f);
    g_disc(120.0f, 160.0f, 23.0f + 5.0f * e, 0.10f + 0.55f * e);
    g_ring(120.0f, 160.0f, 21.0f + 5.0f * e, 1.5f, 0.5f + 0.5f * e);
    g_line(98.0f, 180.0f, 92.0f, 192.0f, 2.5f, 0.7f);
    g_line(142.0f, 180.0f, 148.0f, 192.0f, 2.5f, 0.7f);
    x = lerpf(101.0f, 120.0f, w);
    y = lerpf(175.0f, 161.0f, w);
    g_line(120.0f, 192.0f, x, y, 3.0f, 0.9f);
    g_disc(x, y, 6.0f, 1.0f);
    if (e > 0.35f)
        for (i = 0; i < 4; i++) {
            f32 a = 0.07f + 0.12f * (f32)(i & 1) + 0.5f * (f32)(i >> 1) - 0.06f, r0 = 36.0f, r1 = 36.0f + 10.0f * e;
            g_line(120.0f + r0 * cos_turns(a), 160.0f + r0 * sin_turns(a), 120.0f + r1 * cos_turns(a), 160.0f + r1 * sin_turns(a), 2.5f, e);
        }

    /* the cowbell over the kick: struck, it swings and rings */
    e = pe[P_BELL];
    w = 11.0f * e * sin_turns((1.0f - e) * 2.5f);
    g_line(121.0f, 131.0f, 121.0f, 98.0f, 2.0f, 0.55f);
    p[0] = 116.0f + w * 0.3f; p[1] = 100.0f; p[2] = 126.0f + w * 0.3f; p[3] = 100.0f;
    p[4] = 131.0f + w; p[5] = 118.0f; p[6] = 111.0f + w; p[7] = 118.0f;
    g_fill(p, 4, 0.3f + 0.7f * e);
    g_poly(p, 4, 1, 1.5f, 0.9f);
    if (e > 0.3f)
        for (i = -1; i <= 1; i += 2) {
            g_arc(121.0f + w, 110.0f, 15.0f, i > 0 ? -0.09f : 0.41f, i > 0 ? 0.09f : 0.59f, 1.5f, e);
            g_arc(121.0f + w, 110.0f, 20.0f, i > 0 ? -0.07f : 0.43f, i > 0 ? 0.07f : 0.57f, 1.5f, e * 0.7f);
        }

    /* the claps, up out of the pit */
    if (pe[P_CLAP] > 0.02f) {
        clap(38.0f, 62.0f, pe[P_CLAP]);          /* (where the sign hangs on the other algorithms) */
        clap(122.0f, 66.0f, pe[P_CLAP]);
    }
}

static SMALL void diablo_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, heads;
    f32 dt = vis->dt, t = vis->t, dr = vis->k[0], gl = vis->k[1], pu = vis->k[2], cr = vis->k[3], tq, up, drift, lit, lev;

    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 10.0f);
    if (lev_s < 0.002f) lev_s = 0.0f;
    lev = sat(lev_s * 2.5f);
    if (vis->fresh) {
        seen_n = vis->notes; jump = jv = 0.0f; dive = 0.0f; hit = 0.0f; dive_dir = 1;
        for (i = 0; i < NPIECE; i++) pe[i] = 0.0f;
        for (i = 0; i < NVOICE; i++) seen_serial[i] = vis->v[i].serial;
    }
    for (i = 0; i < NPIECE; i++) pe[i] = maxf(0.0f, pe[i] - dt * FALL[i]);
    for (i = 0; i < NVOICE; i++)
        if (vis->v[i].serial != seen_serial[i]) {
            int k = PIECE[vis->v[i].note % 12];
            seen_serial[i] = vis->v[i].serial;
            pe[k] = 0.4f + 0.6f * (f32)vis->v[i].vel * (1.0f / 127.0f);
            if (k == P_HAT) pe[P_OPEN] = 0.0f;   /* the pedal chokes them */
            else if (k == P_OPEN) pe[P_HAT] = 0.0f;
        }
    if (vis->notes != seen_n) {
        seen_n = vis->notes;
        jv = 45.0f + 80.0f * pu;
        if (algo == 5 && pe[P_KICK] < 0.35f) jv *= 0.5f;                           /* STOMP: the pit goes with the kick */
        hit = 1.0f;
        if (dive <= 0.0f) {                      /* the last one has landed: another goes */
            dive = 1.0f;
            dive_dir = dive_dir > 0 ? -1 : 1;
        }
    }
    if (jump > 0.0f || jv > 0.0f) {
        jv -= 480.0f * dt;
        jump += jv * dt;
        if (jump <= 0.0f) { jump = 0.0f; jv = 0.0f; }
    }
    hit = maxf(0.0f, hit - dt * 3.0f);
    tq = (f32)ifloor(t * 8.0f) * 0.125f;
    drift = (f32)ifloor(6.0f * sin_turns(t * 0.02f));

    g_mode(G_MAX);
    /* the double rainbow: still, lit by GLOW */
    lit = 0.2f + 0.6f * gl;
    g_arc(168.0f, 128.0f, 92.0f, 0.56f, 0.90f, 6.0f, lit);
    g_arc(168.0f, 128.0f, 83.0f, 0.57f, 0.89f, 4.0f, lit * 0.6f);
    g_arc(168.0f, 128.0f, 107.0f, 0.60f, 0.86f, 3.0f, lit * 0.45f);
    cloud(196.0f + drift, 62.0f, 11.0f + 9.0f * gl, 0.34f + 0.2f * gl);
    cloud(54.0f - drift, 96.0f, 13.0f + 9.0f * gl, 0.24f + 0.2f * gl);
    cloud(150.0f + drift * 0.5f, 114.0f, 8.0f + 6.0f * gl, 0.18f + 0.15f * gl);
    if (algo != 5)                               /* (STOMP's sky is the kit's) */
        sign(algo, tq, lev);

    /* the stacks at the two sides, and what comes out of them */
    for (i = 0; i < 2; i++) {
        f32 x = i ? 208.0f : 6.0f, cx = x + 13.0f, dir = i ? -1.0f : 1.0f;
        int j, waves = 1 + (int)(dr * 2.9f);
        g_rect(x, 130.0f, 26.0f, 52.0f, 0.16f);
        g_ring(cx, 144.0f, 8.0f + 2.0f * hit, 2.0f, 0.75f);
        g_ring(cx, 168.0f, 8.0f + 2.0f * hit, 2.0f, 0.75f);
        if (algo == 5) waves = 1;                /* room for the kit */
        for (j = 0; j < waves && lev > 0.02f; j++) {
            f32 wx = cx + dir * (19.0f + 8.0f * (f32)j), s = 5.0f + 8.0f * dr + 3.0f * (f32)j, p[10];
            int k;
            for (k = 0; k < 5; k++) {
                p[k * 2] = wx + dir * ((k & 1) ? 5.0f * dr + 2.0f : 0.0f);
                p[k * 2 + 1] = 156.0f + s * 0.5f * (f32)(k - 2);
            }
            g_poly(p, 5, 0, 1.5f, lev * (0.9f - 0.2f * (f32)j));
        }
    }

    heads_batt(vis);

    if (algo == 5)
        kit(t);

    if (dive > 0.0f) {                           /* over the heads, from one side to the other */
        f32 u = 1.0f - dive, h = 30.0f + 50.0f * pu, base = 178.0f;
        if (algo == 5) { base = 72.0f; h *= 0.6f; }                                /* over the kit, not through it */
        f32 x = dive_dir > 0 ? 30.0f + 180.0f * u : 210.0f - 180.0f * u;
        diver((f32)ifloor(x), (f32)ifloor(base - h * 4.0f * u * (1.0f - u)), dive_dir > 0 ? 1.0f : -1.0f, (u - 0.5f) * 0.9f);
        dive -= dt * 0.9f;
    }

    /* the pit: more of it with CROWD, up together on a note; the stage's edge under it */
    heads = 4 + (int)(cr * 5.0f + 0.5f);
    up = 6.0f + 14.0f * sat(jump * 0.06f);
    for (i = 0; i < heads; i++) {
        f32 x = 16.0f + 208.0f * ((f32)i + 0.5f) / (f32)heads;
        f32 y = (algo == 5 ? 212.0f : 207.0f) + 5.0f * (f32)((i * 5) % 3) - (f32)ifloor(jump * (0.6f + 0.2f * (f32)(i % 3)) * (0.5f + pu));
        punk((f32)ifloor(x), y, (f32)ifloor(up) + 3.0f * (f32)(i & 1), 0.45f + 0.18f * (f32)((i * 3) % 4));
    }
    g_line(10.0f, 231.0f, 230.0f, 231.0f, 3.0f, 0.9f);
}

const InstDef inst_diablo = {
    "STAGEDIVE",
    {255, 110, 165},
    {"DRIVE", "GLOW", "PUNCH", "CROWD"},
    {"CHUG", "GANG", "HAZE", "SWELL", "BOUNCE", "STOMP", "GLINT", "TINE"},
    {{45, 40, 50, 35}, 0, {0, 60, 100, 55}, {0, 55, 0, 0}, {12, 4, 38, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.5f,
    diablo_block, diablo_note, diablo_render, 0, diablo_draw,
};
