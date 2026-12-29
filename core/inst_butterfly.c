/* h1 - BUTTERFLY: inspired by "Butterfly Net" (Caroline Polachek, Desire, I Want to Turn Into You). A choir
 * pad: every voice is four singers a few cents apart (and a fifth, an octave off, for the children), each with
 * a vibrato of its own that comes in late, summed and sung through two vowel formants with a little breath
 * in them. The picture is a swarm of butterflies and a net that stalks them: a note sends one up and the
 * net lunges after it, and a light from a chapel window comes down through the dust.
 *
 *   K1 VOWEL   ooh, oh, aah, eh, ee along the mouth       the wings round off, or come to a point
 *   K2 CHOIR   how many singers, and how far apart        more butterflies, the swarm tighter or looser
 *   K3 SWELL   how slowly the choir opens                 the wings grow and the light blooms
 *   K4 AIR     breath, and the children on top            wings beat faster, the light shafts and dust
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct BAlgo {
    f32 vow;                                     /* where the vowel sits (BVOW), before VOWEL moves it */
    f32 det;                                     /* spread of the singers, against CHOIR */
    f32 lr, la;                                  /* the fifth singer's pitch ratio and level (AIR adds to it) */
    f32 vr, vd;                                  /* vibrato: Hz, cents */
    f32 tr, td;                                  /* tremolo: Hz (-1: three beats to the bar), depth */
    f32 tone;                                    /* the source's low-pass, Hz */
    f32 br;                                      /* breath */
    f32 sw;                                      /* how long the swell takes, against SWELL */
    f32 q;                                       /* formant sharpness */
} BAlgo;

static const BAlgo BA[NALGO] = {
    /*         vow   det   lr    la     vr    vd    tr    td    tone    br    sw    q */
    /* AAH    */ {3.0f, 1.0f, 2.0f, 0.10f, 5.2f, 14.0f, 0.0f, 0.0f, 3200.0f, 0.5f, 1.0f, 1.0f},
    /* OOH    */ {1.0f, 0.8f, 2.0f, 0.05f, 4.8f, 10.0f, 0.0f, 0.0f, 1500.0f, 0.4f, 1.4f, 1.0f},
    /* CHILD  */ {4.2f, 1.2f, 2.0f, 0.90f, 6.4f, 16.0f, 0.0f, 0.0f, 5200.0f, 1.0f, 0.6f, 0.9f},
    /* HYMN   */ {2.4f, 0.6f, 0.5f, 0.50f, 4.4f, 6.0f, 0.0f, 0.0f, 2400.0f, 0.3f, 1.2f, 1.3f},
    /* HUM    */ {0.35f, 0.9f, 2.0f, 0.00f, 4.2f, 12.0f, 0.0f, 0.0f, 1100.0f, 0.35f, 1.0f, 1.4f},
    /* CATHED */ {2.2f, 1.8f, 0.5f, 0.35f, 3.4f, 18.0f, 0.0f, 0.0f, 2600.0f, 0.6f, 2.6f, 0.7f},
    /* WALTZ  */ {3.0f, 1.0f, 2.0f, 0.12f, 5.0f, 12.0f, -1.0f, 0.5f, 3000.0f, 0.5f, 0.8f, 1.0f},
    /* NET    */ {3.6f, 1.1f, 2.0f, 0.30f, 5.6f, 8.0f, 6.5f, 0.65f, 4200.0f, 0.7f, 0.5f, 0.9f},
};

static const f32 BLV[NALGO] = {0.76f, 1.41f, 0.48f, 1.0f, 1.83f, 1.44f, 1.08f, 0.68f};   /* each algorithm's level, to match */

/* the vowels in a row: mm, ooh, oh, aah, eh, ee. F1, F2 in Hz, and how much of F2 */
#define NVOW 6
static const f32 BF1[NVOW] = {260.0f, 330.0f, 460.0f, 780.0f, 550.0f, 280.0f};
static const f32 BF2[NVOW] = {900.0f, 700.0f, 900.0f, 1150.0f, 1800.0f, 2300.0f};
static const f32 BG2[NVOW] = {0.25f, 0.35f, 0.5f, 0.6f, 0.6f, 0.6f};
static const f32 BOFF[4] = {0.0f, -1.0f, 1.0f, 0.6f};      /* where the singers stand, in spreads */

static void butterfly_block(const Blk *b) { (void)b; }

static void butterfly_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    if (!v->u[0]) v->u[0] = 0xB07E0F11u + v->idx * 7919u;
    for (i = 0; i < 5; i++)
        v->s[9 + (i & 3)] = rng_f(&v->u[0]);     /* where each singer's slow drift starts */
    if (v->env < 0.001f) {
        for (i = 0; i < 5; i++)
            v->ph[i] = rng_f(&v->u[0]);
        for (i = 0; i < 5; i++)
            v->s[i] = 0.0f;
        v->s[6] = 0.0f;
    }
}

static void butterfly_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const BAlgo *a = &BA[b->algo];
    f32 *s = v->s;
    f32 age = v->age, k0 = b->k[0], k1 = b->k[1], k2 = b->k[2], k3 = b->k[3];
    f32 f = mtof(v->pitch + b->bend) * b->isr, fhz = f * b->sr;
    f32 tau, sw, tre = 1.0f, g, dg, vib, spread, amp[5], fr[5], norm, nz, lpk, pos, fa, f1, f2, g2;
    f32 vph = s[5] + a->vr * b->isr * (f32)n;
    Svf s1, s2;
    int i, j, ix;

    /* the swell: the choir opens, and its mouth opens with it */
    tau = (0.02f + 1.1f * k2 * k2) * a->sw;
    sw = 1.0f - exp2fx(-1.442695f * age / tau);
    if (a->td > 0.0f) {
        f32 rate = a->tr < 0.0f ? b->bpm * (1.0f / 180.0f) : a->tr;
        tre = 1.0f - a->td * 0.5f * (1.0f + tsin(age * rate + 0.25f));
    }
    g = sw * tre * 0.9f;
    dg = (g - s[6]) / (f32)n;

    /* the singers */
    vph -= (f32)ifloor(vph);
    vib = a->vd * (0.3f + 1.0f * k2) * (0.25f + 0.75f * sat(age * 0.7f));
    spread = a->det * (3.0f + 40.0f * k1);
    amp[0] = 1.0f;
    amp[1] = 1.0f;
    amp[2] = sat(k1 * 2.6f - 0.2f);
    amp[3] = sat(k1 * 2.6f - 0.9f);
    norm = rsqrtf(2.0f + amp[2] * amp[2] + amp[3] * amp[3]) * 1.15f;
    for (i = 0; i < 4; i++) {
        f32 c = BOFF[i] * spread + vib * tsin(vph * (1.0f + 0.11f * (f32)i) + 0.27f * (f32)i)
                + 5.0f * tsin(age * 0.21f * (1.0f + 0.4f * (f32)i) + s[9 + i]);
        fr[i] = minf(f * exp2fx(c * (1.0f / 1200.0f)), 0.45f);
        amp[i] *= norm;
    }
    fr[4] = minf(f * a->lr, 0.45f);
    amp[4] = (a->la + 1.1f * k3 * (a->lr > 1.0f ? 0.7f : 0.45f)) * 0.5f;

    /* the mouth: a vowel, slid along the row (folded back at its ends) by VOWEL */
    pos = a->vow + (k0 - 0.5f) * 4.0f;
    if (pos < 0.0f) pos = -pos;
    if (pos > (f32)(NVOW - 1)) pos = 2.0f * (f32)(NVOW - 1) - pos;
    pos = clampf(pos, 0.0f, (f32)NVOW - 1.001f);
    ix = ifloor(pos);
    fa = pos - (f32)ix;
    f1 = lerpf(BF1[ix], BF1[ix + 1], fa);
    f2 = lerpf(BF2[ix], BF2[ix + 1], fa);
    g2 = lerpf(BG2[ix], BG2[ix + 1], fa) * (0.4f + 0.6f * sw);
    f1 = maxf(f1, fhz * 1.1f);
    f2 = maxf(f2, f1 * 1.3f);
    svf_set(&s1, f1, 4.0f * a->q, b->isr);
    svf_set(&s2, f2, 6.0f * a->q, b->isr);
    lpk = 1.0f - exp2fx(-9.0647f * a->tone * (0.6f + 0.8f * k3) * b->isr);
    nz = a->br * (0.04f + 0.9f * k3) * (1.0f + 1.5f * (1.0f - sw));

    g2 *= s2.k;
    {
        f32 gf1 = s1.k, gg = s[6], lp = s[4], lvl = BLV[b->algo];
        for (i = 0; i < n; i++) {
            f32 x = 0.0f, l1, l2, bp1, bp2;
            for (j = 0; j < 5; j++) {
                x += amp[j] * saw_bl(v->ph[j], fr[j]);
                v->ph[j] += fr[j];
                if (v->ph[j] >= 1.0f) v->ph[j] -= 1.0f;
            }
            x += nz * noise_s(&v->u[0]);
            lp += lpk * (x - lp);
            SVF_TICK(s1, s, lp, l1, bp1);
            SVF_TICK(s2, s + 2, lp, l2, bp2);
            (void)l1; (void)l2;
            gg += dg;
            out[i] = lvl * gg * (bp1 * gf1 * 0.85f + bp2 * g2 * 0.85f + lp * 0.21f);
        }
        s[4] = lp;
    }
    s[5] = vph;
    s[6] = g;
    for (i = 0; i < 4; i++)                      /* nothing left to drift into a denormal */
        if (absf(s[i]) < 1e-15f) s[i] = 0.0f;
    if (absf(s[4]) < 1e-15f) s[4] = 0.0f;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define NB 8
typedef struct PAlgo {
    f32 nb, size, speed, orbit, arch, beam, nspd, mesh;
} PAlgo;
static const PAlgo PA[NALGO] = {
    /*          nb    size   speed  orbit  arch  beam  nspd  mesh */
    /* AAH    */ {6.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.5f, 1.0f, 1.0f},
    /* OOH    */ {5.0f, 0.85f, 0.7f, 0.0f, 0.0f, 0.2f, 0.7f, 0.8f},
    /* CHILD  */ {8.0f, 0.75f, 1.4f, 0.0f, 0.0f, 0.6f, 1.2f, 1.0f},
    /* HYMN   */ {6.0f, 1.0f, 0.8f, 0.0f, 1.0f, 0.8f, 0.8f, 1.0f},
    /* HUM    */ {4.0f, 1.3f, 0.5f, 0.0f, 0.0f, 0.3f, 0.5f, 1.0f},
    /* CATHED */ {6.0f, 1.15f, 0.6f, 0.0f, 1.0f, 1.0f, 0.6f, 0.8f},
    /* WALTZ  */ {6.0f, 1.0f, 0.9f, 1.0f, 0.0f, 0.5f, 0.9f, 1.0f},
    /* NET    */ {7.0f, 0.9f, 1.3f, 0.0f, 0.0f, 0.5f, 1.7f, 1.6f},
};

static f32 bx[NB], by[NB], bvx[NB], bvy[NB], bph[NB], bglow[NB], bboost[NB], bpull[NB];
static f32 cx_, cy_, cvx, cvy, tipx, tipy, tipvx, tipvy, lunge, pcur[8], nretarget;
static uint32_t vser[NVOICE];
static uint8_t bmap[NVOICE];
static int ntarget, nfr;
static f32 sqx[NB], sqy[NB], sext[NB], nqx, nqy, ntx, nty;   /* what is on show: refreshed every sixth frame */

/* a wing in its own units: u out from the body, v up (negative) or down; the fore and hind of one side */
static void wing(f32 x, f32 y, f32 ca, f32 sa, f32 side, f32 ext, f32 sz, f32 pt, f32 a, f32 glow)
{
    f32 fw[10], hw[10], px[5], py[5];
    int i;
    px[0] = 0.1f; py[0] = -0.1f;
    px[1] = 0.35f + 0.2f * pt; py[1] = -1.0f - 0.3f * pt;
    px[2] = 0.95f; py[2] = -0.85f - 0.25f * pt + 0.15f * (1.0f - pt);
    px[3] = 1.0f - 0.1f * pt; py[3] = -0.3f;
    px[4] = 0.3f; py[4] = 0.05f;
    for (i = 0; i < 5; i++) {
        f32 u = px[i] * ext * side * sz, w = py[i] * sz;
        fw[2 * i] = x + u * ca - w * sa;
        fw[2 * i + 1] = y + u * sa + w * ca;
    }
    px[0] = 0.1f; py[0] = 0.05f;
    px[1] = 0.9f; py[1] = 0.15f;
    px[2] = 0.8f - 0.1f * pt; py[2] = 0.65f + 0.1f * (1.0f - pt);
    px[3] = 0.35f; py[3] = 0.75f - 0.1f * pt;
    px[4] = 0.1f; py[4] = 0.3f;
    for (i = 0; i < 5; i++) {
        f32 u = px[i] * ext * side * sz, w = py[i] * sz;
        hw[2 * i] = x + u * ca - w * sa;
        hw[2 * i + 1] = y + u * sa + w * ca;
    }
    g_fill(fw, 5, a * 0.5f);                     /* (fore wing only filled, and steady: the outline carries the glow) */
    g_poly(fw, 5, 1, 1.0f, a * (0.65f + 0.35f * glow));
    g_poly(hw, 5, 1, 1.0f, a * (0.5f + 0.35f * glow));
}

/* the battery: a chrysalis hanging by the window, filled with light up to the charge, segment by segment;
 * on USB power a drop of light runs down its thread into it */
static APART void chrysalis(const Vis *vis)
{
    static const f32 POD[16] = {24.0f, 22.0f, 32.0f, 29.0f, 35.0f, 41.0f, 31.0f, 56.0f, 24.0f, 68.0f, 17.0f, 56.0f, 13.0f, 41.0f, 16.0f, 29.0f};
    f32 br, y;
    int i;
    if (vis->batt < 0.0f) return;
    br = batt_blink(vis);
    y = (f32)(int)(67.0f - 43.0f * sat(vis->batt) + 0.5f);
    g_fill(POD, 8, br);
    g_mode(G_PAINT);                             /* what is still dark */
    g_rect(11.0f, 20.0f, 26.0f, y - 20.0f, 0.0f);
    g_mode(G_MAX);
    g_fill(POD, 8, 0.14f);
    g_mode(G_PAINT);
    for (i = 0; i < 3; i++)                      /* its segments */
        g_line(12.0f, 33.0f + 11.0f * (f32)i, 36.0f, 36.0f + 11.0f * (f32)i, 1.6f, 0.0f);
    g_mode(G_MAX);
    g_poly(POD, 8, 1, 1.2f, 0.75f * br);
    g_line(24.0f, 0.0f, 24.0f, 22.0f, 1.2f, 0.6f);
    if (vis->batt_usb) {
        f32 q = fractf(vis->t * 0.8f);
        g_disc(24.0f, (f32)(int)(2.0f + 20.0f * q), 3.5f, 1.0f);
        g_ring(24.0f, 45.0f, 26.0f, 1.2f, 0.3f + 0.6f * (f32)(int)(q * 4.0f) * 0.25f);
    }
}

static SMALL void butterfly_draw(const Vis *vis)
{
    const PAlgo *pa = &PA[vis->algo];
    f32 dt = vis->dt, t = vis->t, vow = vis->k[0], choir = vis->k[1], swell = vis->k[2], air = vis->k[3];
    f32 nvis, sz, flap, spd, light, r, nrx, nry, pvx, pvy, dx, dy, dl, hx, hy, cx_q, cy_q;
    f32 *p = pcur;
    int i, j, nm;

    if (vis->fresh) {
        for (i = 0; i < NB; i++) {
            bx[i] = 40.0f + 20.0f * (f32)i;
            by[i] = 70.0f + 12.0f * (f32)((i * 5) % 7);
            bvx[i] = bvy[i] = bglow[i] = bboost[i] = bpull[i] = 0.0f;
            bph[i] = 0.37f * (f32)i;
        }
        for (i = 0; i < 8; i++)
            p[i] = (&pa->nb)[i];
        for (i = 0; i < NVOICE; i++)
            vser[i] = vis->v[i].serial;
        cx_ = 60.0f; cy_ = 170.0f;
        cvx = cvy = tipx = tipy = tipvx = tipvy = lunge = 0.0f;
        ntarget = 0;
        nretarget = 1.5f;
    }
    for (i = 0; i < 8; i++)                      /* the scene eases from one algorithm's to the next */
        p[i] += ((&pa->nb)[i] - p[i]) * minf(1.0f, dt * 3.0f);
    nvis = (p[0] * (0.5f + 0.75f * choir)) + 0.01f;
    sz = 15.0f * p[1] * (0.75f + 0.65f * swell);
    spd = p[2];
    flap = (2.4f + 5.0f * air) * (0.6f + 0.4f * spd);

    /* notes: the butterfly a note belongs to bursts up and glows, and the net lunges at it */
    for (j = 0; j < NVOICE; j++) {
        const VVoice *v = &vis->v[j];
        if (v->serial != vser[j]) {
            i = (int)(((uint32_t)v->note * 5u + (uint32_t)j) % NB);
            vser[j] = v->serial;
            bmap[j] = (uint8_t)i;
            bglow[i] = 1.0f;
            bboost[i] = 1.0f;
            bvy[i] -= 120.0f;
            bpull[i] = clampf((60.0f - v->pitch) * 1.4f, -60.0f, 60.0f);
            ntarget = i;
            lunge = 1.0f;
            nretarget = 2.5f / (0.5f + p[6]);
        }
        if (v->on && v->env > bglow[bmap[j]] * 0.8f)
            bglow[bmap[j]] = minf(1.0f, v->env * 0.9f + 0.1f);
    }
    nretarget -= dt;
    if (nretarget <= 0.0f) {
        ntarget = (int)(rng_next(vis->rng) % NB);
        nretarget = (1.4f + 2.0f * rng_f(vis->rng)) / (0.5f + p[6]);
    }

    /* the butterflies: each chases a wandering home, and runs from the net */
    for (i = 0; i < NB; i++) {
        f32 hxx, hyy, orb = p[3], tt = t * spd, loose = 1.0f - 0.45f * choir, ang;
        hxx = 120.0f + (80.0f * loose + 20.0f) * sin_turns(0.071f * tt * (1.0f + 0.17f * (f32)i) + 0.37f * (f32)i);
        hyy = 112.0f + (62.0f * loose + 18.0f) * sin_turns(0.053f * tt * (1.0f + 0.11f * (f32)i) + 0.61f * (f32)i + 0.2f);
        ang = 0.1f * t + (f32)i * (1.0f / (f32)NB);
        hxx = lerpf(hxx, 120.0f + 78.0f * cos_turns(ang) * (0.75f + 0.25f * sin_turns(t * 0.33f)), orb);
        hyy = lerpf(hyy, 112.0f + 64.0f * sin_turns(ang), orb);
        hyy += bpull[i] + 5.0f * cos_turns(bph[i]);
        spring_z(&bx[i], &bvx[i], hxx, 2.0f * spd + 0.5f, 0.4f, dt);
        spring_z(&by[i], &bvy[i], hyy, 2.0f * spd + 0.5f, 0.4f, dt);
        dx = bx[i] - cx_;
        dy = by[i] - cy_;
        dl = dx * dx + dy * dy;
        if (dl < 1600.0f && dl > 1.0f) {         /* it feels the net coming: away */
            dl = sqrtfx(dl);
            bvx[i] += dx / dl * (1.0f - dl * 0.025f) * dt * 900.0f;
            bvy[i] += dy / dl * (1.0f - dl * 0.025f) * dt * 900.0f;
        }
        bx[i] = clampf(bx[i], 14.0f, 226.0f);
        by[i] = clampf(by[i], 16.0f, 224.0f);
        bph[i] += dt * flap * (1.0f + 1.6f * bboost[i]);
        bph[i] -= (f32)ifloor(bph[i]);
        bglow[i] -= dt * 1.1f;
        if (bglow[i] < 0.0f) bglow[i] = 0.0f;
        bboost[i] -= dt * 1.5f;
        if (bboost[i] < 0.0f) bboost[i] = 0.0f;
        bpull[i] *= exp2fx(-dt * 0.9f);
    }

    /* the net: it follows its butterfly, leads it a little, and the bag hangs behind */
    {
        f32 gx = bx[ntarget] + bvx[ntarget] * 0.25f, gy = by[ntarget] + bvy[ntarget] * 0.25f;
        f32 om = (2.2f + 5.0f * lunge) * p[6] + 0.8f;
        spring_z(&cx_, &cvx, gx, om, 0.55f, dt);
        spring_z(&cy_, &cvy, gy, om, 0.55f, dt);
        cx_ = clampf(cx_, 20.0f, 220.0f);
        cy_ = clampf(cy_, 30.0f, 215.0f);
        lunge -= dt * 1.2f;
        if (lunge < 0.0f) lunge = 0.0f;
        spring_z(&tipx, &tipvx, -cvx * 0.1f, 9.0f, 0.3f, dt);
        spring_z(&tipy, &tipvy, 24.0f - cvy * 0.1f, 9.0f, 0.3f, dt);
    }

    /* the chapel window: shafts of light, an arch, motes in the air */
    light = (0.35f + 0.65f * swell) * p[5] * (0.5f + 0.5f * air);
    light = (f32)(int)(light * 3.0f + 0.5f) * (1.0f / 3.0f);        /* the shafts stand still and step */
    g_dim(1.0f);
    for (i = 0; i < 2; i++) {
        f32 x0 = 66.0f + 96.0f * (f32)i;
        g_beam(x0, -6.0f, x0 + 34.0f, 246.0f, 4.0f, 14.0f, 0.3f * light, 0.0f, 1.0f);
    }
    if (p[4] > 0.25f) {
        f32 aa = 0.3f * 0.5f * (f32)(int)(p[4] * 2.0f + 0.5f);   /* the arch fades in two steps */
        g_arc(120.0f, 78.0f, 62.0f, 0.5f, 1.0f, 1.2f, aa);
        g_line(58.0f, 78.0f, 58.0f, 215.0f, 1.0f, aa * 0.7f);
        g_line(182.0f, 78.0f, 182.0f, 215.0f, 1.0f, aa * 0.7f);
        g_line(120.0f, 16.0f, 120.0f, 215.0f, 1.0f, aa * 0.5f);
        g_ring(120.0f, 74.0f, 14.0f + (f32)(int)(3.0f * swell), 1.0f, aa * 0.9f);
    }
    for (i = 0; i < 3 + (int)(6.0f * air); i++) {          /* dust turning in the light */
        f32 ph = (f32)i * 0.173f, yy = 240.0f - fractf(t * (0.012f + 0.004f * (f32)(i & 3)) + ph) * 250.0f;
        f32 xx = 40.0f + 160.0f * fractf(ph * 7.3f) + 8.0f * sin_turns(t * 0.1f + ph * 5.0f);
        g_disc(xx, 3.0f * (f32)(int)(yy * (1.0f / 3.0f)), 1.1f, 0.3f + 0.3f * air);
    }

    /* the net: the bag first, then the hoop and the handle over it */
    r = 26.0f * (0.8f + 0.3f * p[1]);
    nrx = r;
    nry = r * 0.82f;
    nm = 3 + (int)p[7];
    if (nfr % 6 == 0 || vis->fresh) {
        nqx = 6.0f * (f32)(int)(cx_ * (1.0f / 6.0f));        /* the net moves in steps of six */
        nqy = 6.0f * (f32)(int)(cy_ * (1.0f / 6.0f));
        ntx = 6.0f * (f32)(int)(tipx * (1.0f / 6.0f));
        nty = 6.0f * (f32)(int)(tipy * (1.0f / 6.0f));
    }
    nfr++;
    cx_q = nqx;
    cy_q = nqy;
    hx = cx_q + ntx;
    hy = cy_q + nty;
    for (i = 0; i < nm; i++) {
        f32 u = (f32)i / (f32)nm;
        g_line(cx_q + nrx * cos_turns(u), cy_q + nry * sin_turns(u), hx, hy, 1.0f, 0.4f);
    }
    for (i = 1; i < 2 + (int)(0.5f * p[7]); i++) {
        f32 u = (f32)i / (f32)(2 + (int)(0.5f * p[7])), rr = 1.0f - u;
        g_ellipse(lerpf(cx_q, hx, u), lerpf(cy_q, hy, u), nrx * rr, nry * rr, 1.0f, 0.3f);
    }
    g_ellipse(cx_q, cy_q, nrx, nry, 2.0f, 0.95f);
    pvx = 150.0f + 0.3f * (cx_q - 120.0f) - cx_q;
    pvy = 275.0f - cy_q;
    dl = sqrtfx(pvx * pvx + pvy * pvy);
    if (dl > 1.0f) {
        pvx /= dl;
        pvy /= dl;
        g_line(cx_q + pvx * nrx, cy_q + pvy * nry, cx_q + pvx * (nrx + 230.0f), cy_q + pvy * (nry + 230.0f), 3.0f, 0.85f);
    }

    chrysalis(vis);

    /* the butterflies, over the net */
    for (i = 0; i < NB; i++) {
        f32 al = sat(nvis - (f32)i), c = cos_turns(bph[i]), ext, gl = 0.25f * (f32)(int)(bglow[i] * 4.0f);
        f32 qx, qy;
        if ((nfr + i) % 6 == 0 || vis->fresh) {
            sqx[i] = 6.0f * (f32)(int)(bx[i] * (1.0f / 6.0f));
            sqy[i] = 6.0f * (f32)(int)(by[i] * (1.0f / 6.0f));
            sext[i] = (1.0f / 3.0f) * (f32)(int)(3.0f * (0.2f + 0.8f * absf(c)) + 0.5f);
        }
        qx = sqx[i];
        qy = sqy[i];
        if (al < 0.03f)
            continue;
        al = 0.25f * (f32)(int)(al * 4.0f + 0.5f);       /* the swarm steps in and out, and the beat in thirds */
        ext = sext[i];
        wing(qx, qy, 1.0f, 0.0f, 1.0f, ext, sz, vow, al, gl);
        wing(qx, qy, 1.0f, 0.0f, -1.0f, ext, sz, vow, al, gl);
        g_line(qx, qy - sz * 0.35f, qx, qy + sz * 0.65f, 1.8f, al);
        if (gl > 0.5f)
            g_glow(qx, qy, sz * (1.0f + 0.5f * swell), al * gl * 0.4f);
    }
}

const InstDef inst_butterfly = {
    "CHRYSALIS",
    {255, 214, 120},
    {"VOWEL", "CHOIR", "SWELL", "AIR"},
    {"AAH", "OOH", "CHILD", "HYMN", "HUM", "CATHED", "WALTZ", "MESH"},
    {{45, 55, 50, 35}, 0, {30, 60, 100, 85}, {0, 55, 0, 0}, {18, 30, 55, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.428f,
    butterfly_block, butterfly_note, butterfly_render, 0, butterfly_draw,
};
