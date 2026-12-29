/* ISLAND: inspired by "Welcome to My Island" (Caroline Polachek, Desire, I Want to Turn Into You).
 * A bratty formant voice: a saw or pulse source through three vowel resonators, a scoop of pitch at
 * every note-on and, by chance, a flip up an octave into head voice (the yelp, the yodel). The picture
 * is the island: a mound, a palm that bounces and sways, a sea, a moon or a sun, and ripples for notes.
 * The moon's (or sun's) phase is the battery; a glint goes round it on USB power.
 *
 *   K1 VOWEL   a, e, i, o, u, swept                    the palm's fronds open and close
 *   K2 FLIP    how deep the scoop, how likely the flip the moon jumps, the palm hops
 *   K3 BREATH  air in the voice                        mist off the water
 *   K4 GRIT    drive, growl                            a choppy sea, restless fronds
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct IAlgo {
    f32 v0, vspan;                               /* where the vowel starts, how far VOWEL sweeps it (0..1 of a..u) */
    f32 q;                                       /* the formants' sharpness */
    f32 saw, duty;                               /* source: saw against pulse, the pulse's width */
    f32 scoop, srate, osc;                       /* semitones at the note-on (+ comes down, - comes up), per second, overshoot (turns/s) */
    f32 pf, t0, dur;                             /* how likely a flip is at FLIP full, when it starts, how long it lasts */
    f32 vib, vrate;                              /* vibrato: semitones, Hz */
    f32 det, sub, ring;                          /* a detuned stack, a sub octave, a buzz an octave up */
    f32 gain;
} IAlgo;

static const IAlgo IA[NALGO] = {
    {0.18f, 0.80f, 1.0f, 0.70f, 0.35f, -5.0f, 14.0f, 3.0f, 1.0f, 0.00f, 0.14f, 0.15f, 5.5f, 0.00f, 0.0f, 0.0f, 1.10f},   /* YELP */
    {0.00f, 0.60f, 0.8f, 1.00f, 0.50f, -1.5f, 9.0f, 0.0f, 0.5f, 0.00f, 0.10f, 0.35f, 5.2f, 0.00f, 0.0f, 0.0f, 0.52f},    /* AH */
    {0.70f, -0.50f, 0.8f, 0.00f, 0.50f, -3.0f, 6.0f, 0.0f, 0.4f, 0.00f, 0.12f, 0.30f, 4.8f, 0.00f, 0.0f, 0.0f, 0.38f},   /* OOH */
    {0.10f, 0.90f, 1.1f, 0.80f, 0.40f, -2.0f, 10.0f, 0.0f, 1.0f, 0.12f, 0.22f, 0.25f, 6.5f, 0.00f, 0.0f, 0.0f, 0.97f},   /* YODEL */
    {0.30f, 0.70f, 1.6f, 0.20f, 0.22f, 4.0f, 18.0f, 2.0f, 0.8f, 0.00f, 0.08f, 0.10f, 5.0f, 0.00f, 0.5f, 0.0f, 0.73f},    /* BRAT */
    {0.40f, 0.60f, 1.2f, 1.00f, 0.50f, -7.0f, 3.5f, 0.0f, 0.0f, 0.00f, 0.00f, 0.90f, 6.8f, 0.00f, 0.0f, 0.0f, 0.62f},    /* SIREN */
    {0.00f, 0.80f, 0.7f, 1.00f, 0.50f, -0.6f, 4.0f, 0.0f, 0.3f, 0.00f, 0.30f, 0.30f, 4.5f, 0.17f, 0.0f, 0.0f, 0.56f},    /* CHOIR */
    {0.20f, 0.70f, 2.2f, 0.00f, 0.15f, -0.8f, 25.0f, 0.0f, 0.6f, 0.00f, 0.06f, 0.00f, 5.0f, 0.00f, 0.0f, 0.55f, 1.60f},  /* ROBOT */
};

/* a e i o u: three formants each, in Hz */
static const f32 VF[5][3] = {
    {800.0f, 1150.0f, 2800.0f}, {500.0f, 1750.0f, 2600.0f}, {300.0f, 2200.0f, 3000.0f},
    {450.0f, 850.0f, 2700.0f}, {320.0f, 700.0f, 2600.0f},
};
static const f32 FQ[3] = {5.0f, 9.0f, 13.0f};            /* each formant's Q before the algorithm's */
static const f32 FG[3] = {1.0f, 0.75f, 0.45f};           /* and its level */

/* 1 while the note is up in head voice: a flip, in and out, from a moment into the note */
static f32 head_at(const IAlgo *a, f32 age, f32 r1, f32 flip)
{
    if (r1 >= flip * a->pf || a->dur <= 0.0f) return 0.0f;
    return smooth01((age - a->t0) * 33.0f) * (1.0f - smooth01((age - a->t0 - a->dur) * 20.0f));
}

/* the note's pitch offset in semitones at an age: the scoop and the flip */
static f32 pitch_at(const IAlgo *a, f32 age, f32 r1, f32 flip)
{
    f32 sc = a->scoop * (0.25f + flip) * exp2fx(-1.4427f * a->srate * age);
    if (a->osc > 0.0f) sc *= tsin(a->osc * age + 0.25f);
    return sc + 12.0f * head_at(a, age, r1, flip);
}

static void island_block(const Blk *b) { (void)b; }

static void island_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    v->u[0] = 0x15EA1D00u + v->idx * 2654435u + v->serial * 40503u;
    if (v->env < 0.001f) {
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        for (i = 0; i < 6; i++) v->s[i] = 0.0f;
    }
}

static void island_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const IAlgo *a = &IA[b->algo];
    f32 k0 = b->k[0], flip = b->k[1], br = b->k[2], gr = b->k[3];
    f32 base = mtof(v->pitch + b->bend) * b->isr;
    f32 age = v->age, age1 = age + (f32)n * b->isr;
    f32 h0 = head_at(a, age, v->r1, flip), h1 = head_at(a, age1, v->r1, flip);
    f32 r0 = exp2fx(pitch_at(a, age, v->r1, flip) * (1.0f / 12.0f)), r1 = exp2fx(pitch_at(a, age1, v->r1, flip) * (1.0f / 12.0f));
    f32 f0 = base * r0, df = (base * r1 - f0) / (f32)n, f = f0;
    f32 vd = a->vib * sat((age - 0.12f) * 4.0f) * (1.0f + (b->algo == 5 ? flip : 0.0f)), vr = a->vrate * b->isr;
    f32 pos = clampf(a->v0 + a->vspan * k0, 0.0f, 1.0f) * 4.0f, fr, ssum, drive = 1.0f + 3.0f * gr;
    f32 amt = 1.0f - 0.55f * br, air = br * 1.3f;
    f32 dscale = 1.0f / (1.0f + 0.5f * gr);
    Svf fl[3];
    int i, j, vi = (int)pos;
    if (vi > 3) vi = 3;
    fr = pos - (f32)vi;
    for (j = 0; j < 3; j++) {                    /* the formants, blended between two vowels, lifted in head voice */
        f32 fc = lerpf(VF[vi][j], VF[vi + 1][j], fr) * (1.0f + 0.1f * (h0 + h1) * 0.5f);
        svf_set(&fl[j], fc, FQ[j] * a->q, b->isr);
    }
    ssum = a->det > 0.0f ? 0.6f : 1.0f;
    {
        f32 hs = (h1 - h0) / (f32)n, h = h0, duty = 0.0f, vmod = 1.0f, gmul = 1.0f, vk = 0.0578f * vd;
        f32 c0 = FG[0] * fl[0].k, c1 = FG[1] * fl[1].k, c2 = FG[2] * fl[2].k;
        f32 ds = ssum * drive, dq = dscale * amt, og = a->gain * 1.6f, d3 = 0.0578f * a->det * 3.0f, w = 1.0f - a->saw;
        f32 ph0 = v->ph[0], ph3 = v->ph[3], ph4 = v->ph[4], ph5 = v->ph[5];
        f32 inc3 = 46.0f * b->isr;
        for (i = 0; i < n; i++) {
            f32 fv, x, y, lp, bp;
            if ((i & 3) == 0) {                  /* the slow LFOs step every 4 samples: inaudible, saves lookups */
                if (vk != 0.0f) vmod = 1.0f + vk * tsin(ph4);
                if (gr > 0.0f) gmul = 1.0f - gr * 0.5f * (0.5f + 0.5f * tsin(ph3));
            }
            fv = f * vmod;
            if (fv > 0.45f) fv = 0.45f;
            if (w <= 0.0f) x = saw_bl(ph0, fv);  /* only the source in use is computed */
            else {
                duty = a->duty - 0.1f * h;
                h += hs;
                x = a->saw > 0.0f ? a->saw * saw_bl(ph0, fv) + w * pulse_bl(ph0, fv, duty) : pulse_bl(ph0, fv, duty);
            }
            if (a->det > 0.0f) {                 /* CHOIR: three voices, a little apart */
                f32 fa = fv * (1.0f + d3), fb = fv * (1.0f - d3);
                x += saw_bl(v->ph[1], fa) + saw_bl(v->ph[2], fb);
                v->ph[1] += fa;
                v->ph[2] += fb;
                if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
                if (v->ph[2] >= 1.0f) v->ph[2] -= 1.0f;
            }
            if (a->sub > 0.0f) {                 /* the synth bass under the voice */
                x += a->sub * pulse_bl(v->ph[1], fv * 0.5f, 0.5f);
                v->ph[1] += fv * 0.5f;
                if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
            }
            x = softclip(x * ds) * dq + noise_s(&v->u[0]) * air;
            SVF_TICK(fl[0], v->s, x, lp, bp);
            y = c0 * bp;
            SVF_TICK(fl[1], v->s + 2, x, lp, bp);
            y += c1 * bp;
            SVF_TICK(fl[2], v->s + 4, x, lp, bp);
            y += c2 * bp + 0.1f * x;
            if (a->ring > 0.0f)                  /* ROBOT: buzzed an octave up */
                y *= 1.0f - a->ring * (0.5f + 0.5f * tsin(ph5));
            if (gr > 0.0f) y *= gmul;            /* the growl */
            out[i] = softclip(y * (1.0f + 1.5f * gr)) * og;
            ph0 += fv;
            if (ph0 >= 1.0f) ph0 -= 1.0f;
            ph3 += inc3;
            if (ph3 >= 1.0f) ph3 -= 1.0f;
            ph4 += vr;
            if (ph4 >= 1.0f) ph4 -= 1.0f;
            ph5 += fv * 2.0f;
            if (ph5 >= 1.0f) ph5 -= 1.0f;
            f += df;
        }
        v->ph[0] = ph0; v->ph[3] = ph3; v->ph[4] = ph4; v->ph[5] = ph5;
    }
}

/* ---- picture ---------------------------------------------------------------------------- */
#define HY 150.0f                                /* the horizon */
#define NRIP 6
#define NWAVE 3
typedef struct IScene {
    uint8_t sun;                                 /* 0 moon, 1 sun sinking, 2 square moon */
    uint8_t halo, palms, fronds, jag, sq, rays, rings;
} IScene;
static const IScene SC[NALGO] = {
    {0, 0, 1, 6, 0, 0, 0, 0},                    /* YELP */
    {1, 0, 1, 6, 0, 0, 0, 0},                    /* AH */
    {0, 3, 1, 5, 0, 0, 0, 0},                    /* OOH */
    {0, 0, 2, 6, 0, 0, 0, 0},                    /* YODEL */
    {1, 0, 1, 8, 1, 0, 1, 0},                    /* BRAT */
    {0, 0, 1, 6, 0, 0, 0, 1},                    /* SIREN */
    {0, 0, 3, 5, 0, 0, 0, 0},                    /* CHOIR */
    {2, 0, 1, 6, 0, 1, 0, 0},                    /* ROBOT */
};

typedef struct Ripple { f32 x, y, age, a; } Ripple;
static Ripple rip[NRIP];
static f32 lean, leanv, bnc, bncv, moon, moonv;
static int rslot;
static uint32_t seen;

static void palm(f32 bx, f32 by, f32 h, f32 ln, f32 spread, int nf, f32 t, f32 grit, f32 bounce, f32 a)
{
    f32 cx = bx + ln * 0.9f + 5.0f, cy = by - h + bounce * 3.0f, px = bx, py = by;
    int j, k;
    for (j = 1; j <= 4; j++) {                   /* the trunk, leaning, tapering */
        f32 u = (f32)j / 4.0f, x = bx + (cx - bx) * u * u + 6.0f * u * (1.0f - u), y = by - (by - cy) * u;
        g_line(px, py, x, y, 5.0f - 2.4f * u, a * 0.75f);
        px = x;
        py = y;
    }
    for (k = 0; k < nf; k++) {
        f32 th = -0.25f + ((f32)k / (f32)(nf - 1) - 0.5f) * spread, dx = cos_turns(th), dy = sin_turns(th);
        f32 len = (24.0f + 14.0f * h * (1.0f / 70.0f)) * (0.85f + 0.15f * sin_turns((f32)k * 0.37f)), tx = cx, ty = cy;
        f32 droop = 20.0f + 9.0f * absf(dx) - 5.0f * bounce + 6.0f * sin_turns(t * 0.21f + (f32)k * 0.19f) + grit * 4.0f * sin_turns(t * 2.3f + (f32)k * 0.7f);
        for (j = 1; j <= 3; j++) {
            f32 u = (f32)j / 3.0f, x = cx + dx * len * u + ln * 0.15f * u, y = cy + dy * len * u + droop * u * u;
            g_line(tx, ty, x, y, 2.4f - 1.3f * u, a * 0.95f);
            if (j == 2 && (k & 1)) {   /* leaflets, either side of the rib, drooping */
                f32 ll = 8.0f * (1.0f - 0.5f * u), sd = dx >= 0.0f ? 1.0f : -1.0f;
                g_line(x, y, x + sd * ll * 0.5f, y + ll, 1.0f, a * 0.7f);
            }
            tx = x;
            ty = y;
        }
    }
    g_disc(cx - 2.0f, cy + 4.0f, 2.6f, a);
    g_disc(cx + 3.0f, cy + 5.0f, 2.6f, a);
}

/* the moon (or the sun, or the square moon) is the battery: it shows the phase the level leaves of it, the
 * rest in earthshine; on USB power a glint of charge goes round it */
static APART void body_batt(const Vis *vis, int square, f32 x, f32 y, f32 r)
{
    f32 br = 1.0f, off, h = r * 0.85f, q;
    if (vis->batt >= 0.0f) br = batt_blink(vis);
    if (square)
        g_rect(x - h, y - h, 2.0f * h, 2.0f * h, br);
    else
        g_disc(x, y, r, br);
    if (vis->batt < 0.0f) return;
    off = (f32)(int)(2.0f * (square ? h : r) * (0.1f + 0.9f * sat(vis->batt)) + 0.5f);
    if (vis->batt < 0.99f) {                     /* the shadow over it, moving off as it fills */
        g_mode(G_PAINT);
        if (square)
            g_rect(x - h - off, y - h - 1.0f, 2.0f * h, 2.0f * h + 2.0f, 0.0f);
        else
            g_disc(x - off, y, r + 1.0f, 0.0f);
        g_mode(G_MAX);
        if (square) {
            g_line(x - h, y - h, x + h, y - h, 1.0f, 0.4f * br);
            g_line(x - h, y + h, x + h, y + h, 1.0f, 0.4f * br);
            g_line(x - h, y - h, x - h, y + h, 1.0f, 0.4f * br);
        } else
            g_ring(x, y, r, 1.0f, 0.4f * br);
    }
    if (vis->batt_usb) {
        q = (f32)(int)(vis->t * 12.0f) * (1.0f / 16.0f);
        q = fractf(q);
        g_arc(x, y, r + 5.0f, q, q + 0.16f, 3.0f, 1.0f);
        g_disc(x + (r + 5.0f) * cos_turns(q + 0.16f), y + (r + 5.0f) * sin_turns(q + 0.16f), 3.0f, 1.0f);
    }
}

static SMALL void island_draw(const Vis *vis)
{
    const IScene *s = &SC[vis->algo_t < 0.5f ? vis->algo_prev : vis->algo];
    f32 dt = vis->dt, t = vis->t, vowel = vis->k[0], fl = vis->k[1], br = vis->k[2], gr = vis->k[3];
    f32 fade = 0.25f + 0.75f * (f32)(int)(absf(2.0f * vis->algo_t - 1.0f) * 3.0f + 0.5f) * (1.0f / 3.0f), agit, mx = 168.0f, my, mr, wind;
    f32 xy[100], ph, qbm, tq = (f32)(int)(t * 0.6f) * 1.667f, ts = (f32)(int)(t * 2.0f) * 0.5f;   /* stepped clocks: the sea and stars move in jumps */
    int i, j, np;

    if (vis->fresh) {
        seen = vis->notes;
        lean = leanv = bnc = bncv = moon = moonv = 0.0f;
        for (i = 0; i < NRIP; i++) rip[i].a = 0.0f;
    }
    if (vis->notes != seen) {                    /* a note: the palm hops, the moon leaps, and a ripple */
        f32 vel = (f32)vis->v[0].vel * (1.0f / 127.0f);
        seen = vis->notes;
        for (i = 0; i < NVOICE; i++)
            if (vis->v[i].on && vis->v[i].age < 0.1f) { vel = (f32)vis->v[i].vel * (1.0f / 127.0f); break; }
        bncv += 60.0f * (0.4f + vel);
        leanv += (vis->last_pitch > 60.0f ? 1.0f : -1.0f) * 30.0f;
        moonv -= (0.3f + fl * 1.4f) * 120.0f;
        rip[rslot].x = clampf(24.0f + (vis->last_pitch - 36.0f) * 3.4f, 24.0f, 216.0f);
        rip[rslot].y = 172.0f + 44.0f * fractf(vis->last_pitch * 0.37f);
        rip[rslot].age = 0.0f;
        rip[rslot].a = 0.45f + 0.5f * vel;
        rslot = (rslot + 1) % NRIP;
    }
    wind = 5.0f * sin_turns(tq * 0.12f) + 3.0f * sin_turns(tq * 0.31f);
    spring_z(&lean, &leanv, wind, 9.0f, 0.22f, dt);
    spring_z(&bnc, &bncv, 0.0f, 16.0f, 0.18f, dt);
    spring_z(&moon, &moonv, 0.0f, 12.0f, 0.3f, dt);
    agit = 0.35f + 0.65f * (f32)(int)(sat(vis->level * 2.5f) * 3.0f + 0.5f) * (1.0f / 3.0f) + 0.5f * gr;

    g_dim(fade);
    /* sky: stars, the moon or the sun */
    for (i = 0; i < 6; i++) {
        f32 sx = (f32)((i * 97 + 13) % 236 + 2), sy = (f32)((i * 53 + 7) % 100 + 6);
        if (absf(sx - mx) < 34.0f && absf(sy - 56.0f) < 34.0f) continue;
        g_disc(sx, sy, 0.9f + 0.4f * gr, (0.3f + 0.6f * sat(0.5f + 0.5f * sin_turns(ts * (0.2f + 0.05f * (f32)(i % 5)) + (f32)i * 0.3f))) * (0.5f + 0.5f * gr));
    }
    mr = s->sun == 1 ? 30.0f : 21.0f;
    my = (s->sun == 1 ? HY - 10.0f : 54.0f) + (s->sun == 1 ? 0.2f * moon : (f32)(int)(moon * 0.25f) * 4.0f);
    if (s->sun == 1) mx = 150.0f;
    g_glow(mx, my, mr * 1.35f, 0.4f);
    body_batt(vis, s->sun == 2, mx, my, mr);
    for (i = 0; i < s->halo; i++)
        g_ring(mx, my, mr + 8.0f + (f32)i * 8.0f, 1.1f, 0.5f - 0.12f * (f32)i);
    if (s->rays)
        for (i = 0; i < 12; i++) {
            f32 an = (f32)i / 12.0f + ts * 0.03f, c = cos_turns(an), sn = sin_turns(an);
            g_line(mx + c * (mr + 5.0f), my + sn * (mr + 5.0f), mx + c * (mr + 12.0f + 4.0f * sin_turns(ts * 0.8f + (f32)i)), my + sn * (mr + 12.0f + 4.0f * sin_turns(ts * 0.8f + (f32)i)), 1.6f, 0.8f);
        }
    if (s->rings)                                /* SIREN: its sound goes out in rings */
        for (i = 0; i < 3; i++) {
            f32 u = fractf((f32)(int)(t * 2.0f) * 0.175f + (f32)i * 0.333f);   /* steps of half a second */
            g_ring(mx, my, mr + u * 70.0f, 1.2f, 0.6f * (1.0f - u) * (0.4f + 2.0f * (f32)(int)(sat(vis->level * 2.5f) * 3.0f + 0.5f) * (1.0f / 7.5f)));
        }
    if (s->sun == 1) {                           /* nothing of the sun below the horizon */
        g_mode(G_PAINT);
        g_rect(mx - mr * 1.6f, HY, mr * 3.2f, 40.0f, 0.0f);
        g_mode(G_MAX);
    }
    g_dim(fade);

    /* the mound: it hops a little with the palm */
    qbm = (f32)(int)(bnc * 0.25f) * 4.0f;
    g_mode(G_PAINT);
    g_ellipse(100.0f, 152.0f, 60.0f, 15.0f, 0.0f, 0.0f);
    g_mode(G_MAX);
    g_dim(fade);
    g_ellipse(100.0f, 152.0f - 0.4f * qbm, 58.0f, 13.5f + 0.1f * absf(qbm), 1.5f, 0.75f);

    /* mist */
    for (i = 0; i < 3; i++)
        if (br > 0.03f)
            g_beam(fractf(tq * (0.012f + 0.005f * (f32)i) + (f32)i * 0.31f) * 360.0f - 120.0f, HY - 16.0f + (f32)i * 10.0f, fractf(tq * (0.012f + 0.005f * (f32)i) + (f32)i * 0.31f) * 360.0f - 20.0f, HY - 16.0f + (f32)i * 10.0f, 12.0f, 14.0f, 0.5f * br, 0.5f * br, 1.0f);

    /* the sea: lines that rise and fall, and a streak under the moon */
    for (j = 0; j < NWAVE; j++) {
        f32 y0 = HY + 9.0f + 26.0f * (f32)j, amp = (1.0f + 1.4f * (f32)j) * agit * (s->jag ? 1.5f : 1.0f), a = 0.35f + 0.3f * (f32)j / (f32)NWAVE;
        f32 step = s->jag ? 16.0f : (s->sq ? 20.0f : 26.0f), sp = 0.12f + 0.03f * (f32)j, fq = 1.0f / (34.0f + 5.0f * (f32)j), x;
        np = 0;
        for (x = -4.0f; x <= 244.0f && np < 96; x += step) {
            f32 y = y0 + amp * sin_turns(x * fq + tq * sp + (f32)j * 0.3f) + gr * 2.5f * sin_turns(x * 0.09f - tq * 1.7f + (f32)j) * (0.5f + 0.1f * (f32)j);
            if (s->jag) y += (np & 1 ? 1.0f : -1.0f) * amp * 0.55f;
            if (s->sq) {
                y = (f32)((int)(y * 0.25f)) * 4.0f;
                if (np < 94) { xy[np * 2] = x; xy[np * 2 + 1] = y; np++; xy[np * 2] = x + step; xy[np * 2 + 1] = y; np++; }
                continue;
            }
            xy[np * 2] = x;
            xy[np * 2 + 1] = y;
            np++;
        }
        g_poly(xy, np, 0, 1.3f, a);
        ph = absf(sin_turns(tq * 0.3f + (f32)j * 0.21f));
        g_line(mx - 3.0f - (7.0f - 1.2f * (f32)j) * ph, y0 + 1.0f, mx + 3.0f + (7.0f - 1.2f * (f32)j) * ph, y0 + 1.0f, 1.6f, 0.75f * (1.0f - 0.16f * (f32)j));
    }
    /* ripples from the notes */
    for (i = 0; i < NRIP; i++) {
        Ripple *r = &rip[i];
        if (r->a <= 0.01f) continue;
        r->age += dt;
        if (r->age > 1.5f) { r->a = 0.0f; continue; }
        for (j = 0; j < (r->age < 0.75f ? 2 : 1); j++) {
            f32 ag = (f32)(int)(r->age * 4.0f) * 0.25f - 0.25f * (f32)j, rx = 6.0f + ag * 62.0f, k = 1.0f - (f32)(int)(r->age * 4.0f) * (1.0f / 7.2f);
            if (ag > 0.0f)
                g_ellipse(r->x, r->y, rx, rx * 0.2f, 1.2f, r->a * k * k * (1.0f - 0.4f * (f32)j));
        }
    }
    /* the palms: lean and hop step in coarse notches */
    {
        f32 spread = 0.5f + 0.6f * vowel;
        f32 qb = (f32)(int)(bnc * 0.25f) * 4.0f, ql = (f32)(int)(lean * 0.25f) * 4.0f, hop = -absf(qb) * 0.5f;
        if (s->palms >= 2) palm(150.0f, 154.0f, 44.0f, -ql * 0.8f, spread * 0.9f, 5, tq + 3.0f, gr, qb * 0.7f, 0.75f);
        if (s->palms >= 3) palm(60.0f, 156.0f, 52.0f, ql * 0.6f, spread * 0.9f, 5, tq + 6.0f, gr, -qb * 0.6f, 0.75f);
        palm(100.0f, 148.0f + hop, 74.0f, ql, spread, s->fronds, tq, gr, qb, 1.0f);
    }
    g_dim(1.0f);
}

const InstDef inst_island = {
    "CASTAWAY",
    {110, 225, 210},
    {"VOWEL", "FLIP", "BREATH", "GRIT"},
    {"YELP", "AH", "OOH", "YODEL", "BRAT", "SIREN", "CHOIR", "ROBOT"},
    {{40, 50, 15, 20}, 0, {0, 60, 100, 78}, {0, 55, 0, 0}, {12, 4, 38, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.34f,
    island_block, island_note, island_render, 0, island_draw,
};
