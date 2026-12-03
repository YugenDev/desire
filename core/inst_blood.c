/* desire - BLOOD: inspired by "Blood and Butter" (Caroline Polachek, Desire, I Want to Turn Into You), the song with
 * the smallpipes solo in an English summer field. A double-reed chanter (a narrow pulse through two formant peaks, a
 * breath of noise) over a drone, with a grace note struck at the start of every note. The drone is rendered inside
 * each voice, so a voice stays one voice. The picture is that field: hills, long grass, three drone pipes that
 * shake with the drone, and a heart that beats at every note. Notes ripple through the grass and throw sparks.
 *
 *   K1 DRONE   how loud the drone is                    the pipes grow longer and shake harder
 *   K2 GRACE   the cut at the start of a note           sparks fly off the heart (none at 0)
 *   K3 REED    narrower, buzzier reed                   the field grows tall and thin
 *   K4 AIR     breath, and wind                         the grass sways, seeds drift
 */
#include "internal.h"
#include "dsp.h"

static f32 flr(f32 x) { return (f32)(int)x; }                           /* x >= 0 */

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct BAlgo {
    f32 duty;                                    /* reed pulse width at REED = 0.5 */
    f32 f1, f2, q;                               /* the two formant peaks (Hz), their sharpness */
    f32 fm;                                      /* how much of the sound goes through them */
    f32 breath;                                  /* noise that is always there */
    f32 drone, d2;                               /* drone level, the second drone's semitones from the note */
    f32 lp;                                      /* low-pass on the whole (Hz) */
    f32 drive, gain;
    f32 det;                                     /* a second reed, out of tune (musette) */
} BAlgo;

static const BAlgo BA[8] = {
    {0.30f, 900.0f, 2100.0f, 3.0f, 0.55f, 0.04f, 0.70f, -24.0f, 5000.0f, 1.0f, 1.00f, 0.0f},          /* SMALL */
    {0.18f, 1200.0f, 2800.0f, 4.0f, 0.80f, 0.03f, 1.00f, -24.0f, 9000.0f, 1.6f, 0.85f, 0.0f},         /* HIGHLND */
    {0.40f, 700.0f, 1700.0f, 2.5f, 0.50f, 0.10f, 0.45f, -17.0f, 3500.0f, 0.9f, 1.00f, 0.0f},          /* UILLEANN */
    {0.35f, 600.0f, 1400.0f, 2.0f, 0.40f, 0.05f, 0.85f, -24.0f, 1800.0f, 0.8f, 1.20f, 0.0f},          /* BUTTER */
    {0.28f, 1000.0f, 2400.0f, 2.0f, 0.50f, 0.30f, 0.50f, -24.0f, 2800.0f, 0.8f, 1.10f, 0.0f},         /* FIELD */
    {0.22f, 1500.0f, 3200.0f, 5.0f, 0.90f, 0.03f, 0.60f, -24.0f, 7000.0f, 1.2f, 0.85f, 0.007f},       /* MUSETTE */
    {0.12f, 1400.0f, 2600.0f, 6.0f, 1.00f, 0.02f, 0.30f, -12.0f, 6000.0f, 1.3f, 0.80f, 0.0f},         /* REED */
    {0.20f, 1000.0f, 2200.0f, 4.0f, 0.70f, 0.06f, 1.20f, -24.0f, 8000.0f, 5.0f, 0.55f, 0.0f},         /* BLOODY */
};

static void blood_block(const Blk *b) { (void)b; }

static void blood_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    if (!v->u[0]) v->u[0] = 0xB100D5u + v->idx * 7919u;
    if (v->env < 0.001f) {
        for (i = 0; i < 5; i++) v->ph[i] = 0.0f;
        for (i = 0; i < 6; i++) v->s[i] = 0.0f;
        v->s[6] = 1.0f;                          /* the gate the last block ended on */
    }
}

static void blood_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const BAlgo *a = &BA[iclamp(b->algo, 0, 7)];
    f32 drone = b->k[0], grace = b->k[1], reed = b->k[2], air = b->k[3];
    f32 base = v->pitch + b->bend, t = v->age;
    f32 len = 0.010f + 0.012f * grace, off = 0.0f, gate = 1.0f, up = 3.0f + 2.0f * (f32)(int)(v->r1 * 2.99f);
    f32 duty = clampf(a->duty * lerpf(1.6f, 0.45f, reed), 0.06f, 0.5f);
    f32 fm = sat(a->fm * (0.3f + 1.2f * reed)), nz = a->breath + 0.9f * air * air;
    f32 dl = a->drone * drone * 1.6f, lpk = minf(0.9f, H1_TAU * a->lp * b->isr), kd = H1_TAU * 900.0f * b->isr;
    f32 f, fd, fd2, g0 = v->s[6], dg, drv = a->drive, norm = 1.0f / softclip(drv * 0.7f);
    Svf s1, s2;
    int i;

    if (grace > 0.03f) {                         /* piping cuts and strikes: a blip up, a gap, (a tap below) */
        if (t < len) off = up;
        else if (t < len + 0.004f) gate = 0.25f;
        else if (grace > 0.5f && t < 2.0f * len + 0.004f) off = -5.0f;
        else if (grace > 0.5f && t < 2.0f * len + 0.008f) gate = 0.25f;
    }
    f = minf(mtof(base + off) * b->isr, 0.4f);
    fd = minf(mtof(base - 12.0f) * b->isr, 0.4f);
    fd2 = minf(mtof(base + a->d2) * b->isr, 0.4f);
    svf_set(&s1, a->f1 * (0.8f + 0.5f * reed), a->q, b->isr);
    svf_set(&s2, a->f2, a->q, b->isr);
    dg = (gate - g0) * (1.0f / (f32)n);

    for (i = 0; i < n; i++) {
        f32 p = pulse_bl(v->ph[0], f, duty), xin, lp1, bp1, lp2, bp2, y, d;
        if (a->det > 0.0f) {
            p = 0.6f * (p + pulse_bl(v->ph[4], f * (1.0f + a->det), duty));
            v->ph[4] += f * (1.0f + a->det);
            if (v->ph[4] >= 1.0f) v->ph[4] -= 1.0f;
        }
        xin = p + nz * noise_s(&v->u[0]);
        SVF_TICK(s1, v->s, xin, lp1, bp1);
        SVF_TICK(s2, v->s + 2, xin, lp2, bp2);
        y = p * (1.0f - fm) * 0.7f + (bp1 * s1.k + bp2 * s2.k * 0.7f) * fm * 1.6f;
        d = 0.62f * pulse_bl(v->ph[1], fd, 0.35f) + 0.38f * pulse_bl(v->ph[2], fd2, 0.35f);
        v->s[4] += kd * (d - v->s[4]);           /* the drone: darker than the chanter */
        y += dl * v->s[4];
        v->s[5] += lpk * (y - v->s[5]);
        out[i] = softclip(v->s[5] * drv * (g0 + dg * (f32)i)) * norm * a->gain * 0.7f;
        v->ph[0] += f;
        if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
        v->ph[1] += fd;
        if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
        v->ph[2] += fd2;
        if (v->ph[2] >= 1.0f) v->ph[2] -= 1.0f;
    }
    v->s[6] = gate;
}

/* ---- picture ---------------------------------------------------------------------------- */
typedef struct VAlgo {
    f32 hill, hf;                                /* hill height and how busy the ridge is */
    f32 gs, gh;                                  /* grass: spacing and height */
    f32 pw;                                      /* drone pipes' width */
    f32 heart;                                   /* heart size */
    f32 ws;                                      /* wind speed, turns a second */
    f32 sun;                                     /* the butter sun's size (0: none, and dusk light shafts instead) */
    f32 nf, fs;                                  /* poppies: how many (of 8) and how big */
    f32 hz;                                      /* heat haze over the horizon */
} VAlgo;

static const VAlgo VA[8] = {
    {10.0f, 1.0f, 5.0f, 30.0f, 3.4f, 1.00f, 0.25f, 14.0f, 5.0f, 1.0f, 0.6f},    /* SMALL */
    {24.0f, 1.8f, 6.0f, 26.0f, 4.2f, 1.00f, 0.35f, 0.0f, 3.0f, 0.9f, 0.0f},     /* HIGHLND */
    {8.0f, 0.8f, 4.5f, 34.0f, 3.0f, 0.90f, 0.18f, 10.0f, 4.0f, 1.1f, 0.8f},     /* UILLEANN */
    {8.0f, 0.8f, 4.0f, 22.0f, 3.8f, 1.15f, 0.15f, 26.0f, 2.0f, 1.2f, 1.0f},     /* BUTTER */
    {12.0f, 1.2f, 3.6f, 44.0f, 3.0f, 1.00f, 0.30f, 12.0f, 8.0f, 0.8f, 0.5f},    /* FIELD */
    {10.0f, 1.4f, 5.0f, 30.0f, 3.0f, 1.00f, 0.40f, 0.0f, 6.0f, 1.0f, 0.0f},     /* MUSETTE */
    {6.0f, 1.0f, 3.4f, 52.0f, 2.6f, 0.90f, 0.22f, 8.0f, 1.0f, 0.8f, 0.3f},      /* REED */
    {16.0f, 1.1f, 5.0f, 28.0f, 4.4f, 1.35f, 0.50f, 32.0f, 8.0f, 1.4f, 1.2f},    /* BLOODY */
};

#define NB 76
#define NR 6
#define NS 16
#define NPL 10
#define NF 8
#define HX 60.0f
#define HY 64.0f
#define SX 72.0f
#define SY 124.0f
#define BX 172.0f
#define BY 150.0f
static f32 bb[NB], bv[NB];                       /* each blade: how far its tip leans, and how fast */
static f32 rx[NR], ra[NR], rg[NR];               /* ripples through the grass: where, how long ago, how strong */
static f32 sx[NS], sy[NS], svx[NS], svy[NS], sl[NS];
static f32 po[NF], pov[NF];                      /* each poppy: how open, how fast it opens */
static f32 pop, popv, en, ph_p[3], gsm, ghm, hillm, hfm, pwm, hsm, wsm, sunm, wt, bag, bagv, hra, nfm, fsm, hzm, wq, eq;   /* wq, eq: wind phase and level, stepped so a still scene stays still */
static int rn, lastalgo;
static uint32_t seen;

/* ease toward a target, and land on it, so a settled scene stops changing */
static void ez(f32 *x, f32 to, f32 k)
{
    *x += (to - *x) * k;
    if (absf(to - *x) < 0.02f) *x = to;
}

static f32 hashf(uint32_t i)
{
    i *= 2654435761u;
    i ^= i >> 15;
    i *= 2246822519u;
    i ^= i >> 13;
    return (f32)((i >> 8) & 0xffffu) * (1.0f / 65536.0f);
}

static f32 ridge(f32 x, f32 base, f32 amp, f32 fr, f32 ph)
{
    return base - amp * (sin_turns(x * 0.0042f * fr + ph) + 0.5f * sin_turns(x * 0.0113f * fr + ph * 2.3f));
}

/* the sky: a low sun melting into butter (drips off its rim), heat haze over the horizon; no sun, dusk light shafts */
static APART void blood_sky(f32 t, f32 air)
{
    int i;
    if (sunm > 1.0f) {
        f32 r = sunm * 0.6f;
        g_ring(SX, SY, sunm * 1.0f, 1.2f, 0.4f);
        g_ring(SX, SY, sunm * 1.5f, 1.0f, 0.2f);
        g_disc(SX, SY, r, 0.85f);
        for (i = 0; i < 3; i++) {
            f32 u = fractf(flr(t * 1.6f) * 0.0625f + 0.33f * (f32)i), x = SX + (f32)(i - 1) * r * 0.55f, y = SY + r * (i == 1 ? 0.95f : 0.8f) - 1.0f;
            f32 l = (4.0f + 34.0f * u * u) * (0.6f + hashf((uint32_t)i + 9u)), al = 1.0f - u * u * u;
            g_beam(x, y - 3.0f, x, y + l, 0.28f * r, 0.12f * r, 0.8f * al, 0.45f * al, 0.4f);
            g_disc(x, y + l + 1.5f, 0.1f * r + 1.0f + 1.2f * u, 0.85f * al);
        }
    }
    if (hzm > 0.05f) {
        for (i = 0; i < 2; i++) {
            f32 xy[18], amp = hzm * (1.5f + 3.0f * air);
            int k;
            for (k = 0; k < 9; k++) {
                xy[k * 2] = (f32)k * 30.0f;
                xy[k * 2 + 1] = SY + sunm * 0.6f + 7.0f + 9.0f * (f32)i + amp * sin_turns(flr(t * 1.5f) * 0.25f - (f32)k * 0.17f + (f32)i * 0.4f);
            }
            g_poly(xy, 9, 0, 1.0f, 0.2f * sat(hzm));
        }
    }
    if (sunm < 1.5f) {
        f32 a = 0.14f * sat(1.5f - sunm);
        g_beam(30.0f, -4.0f, 96.0f, 170.0f, 12.0f, 30.0f, a, a * 0.2f, 1.0f);
        g_beam(78.0f, -4.0f, 128.0f, 170.0f, 8.0f, 22.0f, a, a * 0.2f, 1.0f);
    }
}

/* the bagpipe: the bag (swells with the drone, squeezed by a note), blowpipe, chanter whose finger holes follow the
 * note, three drones that shake and trail ribbons */
static APART void blood_pipes(const Vis *vis, f32 w)
{
    static const f32 DX[3] = {-13.0f, 0.0f, 13.0f}, PL[3] = {104.0f, 86.0f, 66.0f}, PF[3] = {2.3f, 3.1f, 4.3f};
    f32 drone = vis->k[0], bg = flr(bag * 20.0f) * 0.05f, rx_ = 27.0f * bg, ry = 20.0f * bg, cx = BX - 8.0f, cy = BY + ry * 0.9f, ex = BX - 24.0f, ey = 216.0f;
    int j, k, fing = (int)vis->last_pitch;
    g_ellipse(BX, BY, rx_, ry, 0.0f, 0.34f);
    g_ellipse(BX, BY, rx_, ry, 1.6f, 0.75f);
    g_ellipse(BX, BY, rx_ * 0.42f, ry, 1.0f, 0.35f);
    g_line(BX - rx_ * 0.9f, BY - ry * 0.3f, BX + rx_ * 0.9f, BY + ry * 0.3f, 1.0f, 0.3f);
    g_line(BX - rx_ - 2.0f, BY - ry * 0.2f, BX - rx_ - 15.0f, BY - ry - 10.0f, 2.4f, 0.7f);   /* the blowpipe */
    g_disc(BX - rx_ - 16.0f, BY - ry - 11.0f, 2.6f, 0.85f);
    g_line(cx, cy, ex, ey, 3.2f, 0.7f);
    g_disc(ex, ey, 4.4f, 0.8f);
    for (k = 0; k < 6; k++) {
        f32 u = 0.3f + 0.11f * (f32)k;
        g_disc(cx + (ex - cx) * u, cy + (ey - cy) * u, 1.5f, ((fing >> k) & 1) && eq > 0.08f ? 0.2f : 1.0f);
    }
    for (j = 0; j < 3; j++) {
        f32 L = PL[j] * (0.78f + 0.3f * drone), sh = (0.8f + 8.0f * drone * (0.25f + eq)) * (0.5f + 0.5f * (f32)(j + 1) / 3.0f);
        f32 xy[6], rb[6], bx = BX + DX[j] * bg, by = BY - ry * 0.8f, tx, ty;
        ph_p[j] += vis->dt * PF[j] * (1.0f + 3.0f * eq);
        tx = bx - 0.3f * L + sh * sin_turns(flr(ph_p[j] * 5.0f) * 0.2f);
        ty = by - L;
        xy[0] = bx; xy[1] = by;
        xy[2] = bx - 0.15f * L + 0.4f * sh * sin_turns(flr(ph_p[j] * 5.0f) * 0.2f - 0.1f); xy[3] = by - 0.5f * L;
        xy[4] = tx; xy[5] = ty;
        g_poly(xy, 3, 0, w, 0.6f);
        g_disc(xy[2], xy[3], w * 0.9f, 0.85f);                       /* a bead on each pipe */
        g_disc(bx - 0.04f * L, by - 0.2f * L, w, 0.85f);
        g_ring(tx, ty - 2.0f, w * 1.2f + 6.0f * eq, 1.2f, 0.7f);     /* the bell */
        rb[0] = tx; rb[1] = ty;                                      /* a ribbon in the wind */
        rb[2] = tx + 5.0f * sin_turns(wq + (f32)j * 0.3f); rb[3] = ty + 12.0f;
        rb[4] = tx + 9.0f * sin_turns(wq * 1.3f + (f32)j * 0.3f - 0.2f); rb[5] = ty + 24.0f;
        g_poly(rb, 3, 0, 2.0f, 0.9f);
    }
}

/* poppies standing in the grass: they open and nod at notes */
static APART void blood_poppies(f32 wind, f32 dt)
{
    int i;
    for (i = 0; i < NF; i++) {
        f32 al = sat(nfm - (f32)i), x = 16.0f + 28.0f * (f32)i + 12.0f * hashf((uint32_t)i + 60u), h = 40.0f + 26.0f * hashf((uint32_t)i + 70u);
        f32 b = wind * 0.9f * sin_turns(wq + x * 0.011f) - 4.0f * pov[i], r, xy[6];
        spring_z(&po[i], &pov[i], 0.35f + 0.3f * eq, 11.0f, 0.3f, dt);
        if (al <= 0.0f) continue;
        r = fsm * (3.2f + 5.0f * clampf(po[i], 0.0f, 1.3f));
        xy[0] = x; xy[1] = 218.0f;
        xy[2] = x + 0.3f * b; xy[3] = 218.0f - 0.55f * h;
        xy[4] = x + b; xy[5] = 218.0f - h;
        g_dim(al);
        g_poly(xy, 3, 0, 1.3f, 0.55f);
        g_disc(xy[4], xy[5], r, 0.97f);
        g_disc(xy[4] - 0.6f * r, xy[5] - 0.3f * r, 0.6f * r, 1.0f);
        g_mode(G_PAINT);
        g_disc(xy[4], xy[5], 0.25f * r + 0.3f, 0.12f);                /* the dark eye */
        g_mode(G_MAX);
        g_dim(1.0f);
    }
}

static SMALL void blood_draw(const Vis *vis)
{
    const VAlgo *a = &VA[iclamp(vis->algo, 0, 7)];
    f32 dt = vis->dt, t = vis->t, drone = vis->k[0], grace = vis->k[1], reed = vis->k[2], air = vis->k[3];
    f32 lvl = 0.0f, e, wind, ease = vis->algo != lastalgo ? 1.0f : 0.0f, hr, beat, gh;
    int i, j, nb;

    if (vis->fresh) {
        seen = vis->notes;
        pop = popv = en = 0.0f;
        rn = 0;
        hra = 9.0f; bag = 0.9f; bagv = 0.0f;
        for (i = 0; i < NR; i++) ra[i] = 99.0f;
        for (i = 0; i < NS; i++) sl[i] = 0.0f;
        for (i = 0; i < NF; i++) po[i] = pov[i] = 0.0f;
        for (i = 0; i < NB; i++) bb[i] = bv[i] = 0.0f;
        gsm = a->gs; ghm = a->gh; hillm = a->hill; hfm = a->hf; pwm = a->pw; hsm = a->heart; wsm = a->ws; sunm = a->sun;
        nfm = a->nf; fsm = a->fs; hzm = a->hz;
    }
    lastalgo = vis->algo;
    ez(&gsm, a->gs, ease); ez(&ghm, a->gh, ease); ez(&hillm, a->hill, ease);
    ez(&hfm, a->hf, ease); ez(&pwm, a->pw, ease); ez(&hsm, a->heart, ease);
    ez(&wsm, a->ws, ease); ez(&sunm, a->sun, ease);
    ez(&nfm, a->nf, ease); ez(&fsm, a->fs, ease); ez(&hzm, a->hz, ease);
    wt += dt * wsm;
    hra += dt * 1.3f;
    for (i = 0; i < NVOICE; i++)
        if (vis->v[i].on) lvl = maxf(lvl, vis->v[i].env);
    en += (lvl - en) * minf(1.0f, dt * 6.0f);
    eq = flr(en * 6.0f) * (1.0f / 6.0f);
    wq = flr(wt * 10.0f) * 0.1f;

    if (vis->notes != seen) {                    /* a note: the heart beats, the grass ripples, sparks fly */
        int nsp = (int)(grace * 6.0f + 0.5f);
        uint32_t k = vis->notes;
        seen = vis->notes;
        popv += 3.0f;
        hra = 0.0f;
        bagv -= 1.6f;                            /* the piper squeezes the bag */
        pov[k % NF] += 7.0f; pov[(k + 3u) % NF] += 4.0f;
        rx[rn] = 16.0f + 208.0f * sat((vis->last_pitch - 36.0f) * (1.0f / 60.0f));
        ra[rn] = 0.0f;
        rg[rn] = 0.6f + 0.4f * lvl;
        rn = (rn + 1) % NR;
        for (j = 0; j < nsp; j++) {
            for (i = 0; i < NS && sl[i] > 0.0f; i++) {}
            if (i == NS) break;
            {
                f32 ang = hashf(k * 31u + (uint32_t)j) * H1_TAU * 0.75f - 2.0f, sp = 70.0f + 80.0f * hashf(k * 17u + (uint32_t)j + 5u);
                sx[i] = HX; sy[i] = HY - 10.0f;
                svx[i] = sp * cos_turns(ang * 0.159155f); svy[i] = sp * sin_turns(ang * 0.159155f) - 40.0f;
                sl[i] = 1.0f;
            }
        }
    }
    spring_z(&pop, &popv, 0.0f, 18.0f, 0.3f, dt);
    spring_z(&bag, &bagv, 0.9f + 0.22f * drone + 0.06f * eq, 14.0f, 0.35f, dt);
    for (i = 0; i < NR; i++) ra[i] += dt;
    wind = 3.0f + 9.0f * air + 3.0f * eq;

    blood_sky(t, air);
    for (j = 0; j < 3; j++) {                    /* three ridges */
        f32 xy[26], base = 128.0f + 22.0f * (f32)j, amp = hillm * (1.0f - 0.2f * (f32)j);
        for (i = 0; i < 13; i++) {
            f32 x = (f32)i * 20.0f;
            xy[i * 2] = x;
            xy[i * 2 + 1] = ridge(x, base, amp, hfm, 0.2f + 0.31f * (f32)j);
        }
        g_poly(xy, 13, 0, 1.4f, 0.3f + 0.15f * (f32)j);
    }
    blood_pipes(vis, pwm);

    /* the grass: three rows deep, each blade a spring that the wind and the ripples push */
    nb = (int)(240.0f / gsm) + 1;
    if (nb > NB) nb = NB;
    gh = ghm * (0.75f + 0.5f * reed);
    for (i = 0; i < nb; i++) {
        f32 x0 = (f32)i * gsm + 3.0f * hashf((uint32_t)i), row = (f32)(i % 3), yb = 210.0f + 12.0f * row + 3.0f * sin_turns(x0 * 0.013f);
        f32 h = gh * (0.7f + 0.3f * hashf((uint32_t)i + 99u)) * (0.75f + 0.12f * row), tgt, bend, xy[6], w = 1.5f - 0.7f * reed * 0.8f, al;
        tgt = wind * sin_turns(wq + x0 * 0.011f + 0.3f * row) * (0.6f + 0.4f * hashf((uint32_t)i + 7u));
        for (j = 0; j < NR; j++) {
            f32 dx = x0 - rx[j], d = (absf(dx) - 150.0f * ra[j]) * (1.0f / 16.0f);
            if (ra[j] < 3.0f)
                tgt += (dx > 0.0f ? 1.0f : -1.0f) * rg[j] * 22.0f * exp2fx(-d * d * 1.44f) * exp2fx(-ra[j] * 1.2f);
        }
        spring_z(&bb[i], &bv[i], tgt, 15.0f, 0.3f, dt);
        bend = clampf(bb[i], -h * 0.9f, h * 0.9f);
        bend = 2.0f * (flr(bend * 0.5f + 64.5f) - 64.0f);          /* steps of 2 px */
        e = bend / h;
        xy[0] = x0; xy[1] = yb;
        xy[2] = x0 + bend * 0.3f; xy[3] = yb - h * 0.55f;
        xy[4] = x0 + bend; xy[5] = yb - h * (1.0f - 0.5f * e * e);
        al = 0.35f + 0.2f * row + 0.15f * sat(absf(bend) * 0.15f);
        g_poly(xy, 3, 0, w, al);
    }
    blood_poppies(wind, dt);

    /* the heart: the blood of it, and a pulse that leaves it at every note */
    beat = sin_turns(flr(t * 7.2f) * 0.125f);
    beat = beat > 0.0f ? beat * beat * beat * beat : 0.0f;
    hr = 18.0f * hsm * (1.0f + 0.2f * pop + 0.04f * beat);
    if (pop > 0.02f) g_glow(HX, HY, hr * 1.9f, 0.25f * sat(pop * 1.5f));
    if (hra < 1.0f) g_ring(HX, HY, hr + 70.0f * hra, 1.4f, 0.5f * (1.0f - hra));
    g_disc(HX - 0.52f * hr, HY - 0.28f * hr, 0.58f * hr, 0.9f);
    g_disc(HX + 0.52f * hr, HY - 0.28f * hr, 0.58f * hr, 0.9f);
    {
        f32 tri[6];
        tri[0] = HX - 1.06f * hr; tri[1] = HY - 0.12f * hr;
        tri[2] = HX + 1.06f * hr; tri[3] = HY - 0.12f * hr;
        tri[4] = HX; tri[5] = HY + 1.08f * hr;
        g_fill(tri, 3, 0.9f);
    }

    /* sparks off the heart (the cuts), and dandelion seeds on the breeze */
    for (i = 0; i < NS; i++) {
        if (sl[i] <= 0.0f) continue;
        svy[i] += 140.0f * dt;
        sx[i] += svx[i] * dt;
        sy[i] += svy[i] * dt;
        sl[i] -= dt * 1.4f;
        if (sl[i] > 0.0f) g_disc(sx[i], sy[i], 0.8f + 1.8f * sl[i], 0.4f + 0.55f * sl[i]);
    }
    for (i = 0; i < (int)(air * (f32)NPL + 0.5f); i++) {
        f32 sp = 8.0f + 20.0f * hashf((uint32_t)i + 300u), x = fractf(hashf((uint32_t)i + 400u) + t * sp * 0.004f) * 260.0f - 10.0f;
        f32 y = 70.0f + 90.0f * hashf((uint32_t)i + 500u) + 8.0f * sin_turns(t * 0.3f + hashf((uint32_t)i));
        g_disc(x, y, 1.1f, 0.7f);
        g_line(x, y, x - 4.0f, y - 3.0f, 0.8f, 0.4f);
        g_line(x, y, x - 4.5f, y + 0.5f, 0.8f, 0.3f);
    }
}

const InstDef inst_blood = {
    "BLOOD",
    {235, 52, 72},
    {"DRONE", "GRACE", "REED", "AIR"},
    {"SMALL", "HIGHLND", "UILLEANN", "BUTTER", "FIELD", "MUSETTE", "REED", "BLOODY"},
    {{50, 40, 50, 25}, 0, {3, 55, 100, 70}, {0, 55, 0, 0}, {12, 4, 38, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.14f,
    blood_block, blood_note, blood_render, 0, blood_draw,
};
