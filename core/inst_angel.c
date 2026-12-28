/* ANGEL: inspired by "Angel on a Satellite" (Magdalena Bay, Imaginal Disk). No video for it was found: the picture is an
 * interpretation. Plucked, ethereal sounds (harp, kalimba, celesta bells) built from a few decaying sine partials with
 * shimmering octave overtones and a soft choir-like halo of detuned voices. The picture is a small winged angel sitting
 * on a satellite, orbiting a planet against the stars: signal rings pulse from the dish on every note and feathers drift.
 *
 *   K1 SHINE   how much of the octave overtones      glints on the panels
 *   K2 HALO    the detuned choir behind each note    the angel's halo grows
 *   K3 DECAY   how long the notes ring               rings and feathers last longer
 *   K4 AIR     brightness and the breath of the pluck  more feathers drift
 *
 * ANGEL a bell harp, HARP plucked strings, HALO a choir of overtones, ORBIT a doppler glide with tremolo, SIGNAL an FM
 * ping, STARS twinkling highs, CELESTA a bar bell, WINGS a pluck with a rush of air.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct AAlgo {
    f32 r[3];                    /* partial ratios */
    f32 a[3];                    /* their weights */
    f32 t[3];                    /* their ring time constants, seconds */
    f32 tr;                      /* transpose, semitones */
    f32 lev;                     /* level */
    f32 hw;                      /* halo weight */
} AAlgo;

static const AAlgo AA[NALGO] = {
    /* ANGEL   */ {{1.0f, 2.0f, 3.01f}, {1.0f, 0.5f, 0.25f}, {1.4f, 0.9f, 0.5f}, 0.0f, 0.89f, 0.7f},
    /* HARP    */ {{1.0f, 2.0f, 3.0f}, {1.0f, 0.45f, 0.2f}, {1.6f, 0.7f, 0.3f}, 0.0f, 0.90f, 0.5f},
    /* HALO    */ {{1.0f, 2.0f, 1.004f}, {0.6f, 0.35f, 0.5f}, {2.6f, 1.8f, 2.6f}, 0.0f, 0.9f, 1.4f},
    /* ORBIT   */ {{1.0f, 2.0f, 2.99f}, {1.0f, 0.45f, 0.25f}, {1.5f, 0.8f, 0.4f}, 0.0f, 1.0f, 0.6f},
    /* SIGNAL  */ {{1.0f, 3.0f, 2.0f}, {1.0f, 0.5f, 0.3f}, {1.0f, 0.4f, 0.5f}, 0.0f, 1.34f, 0.5f},
    /* STARS   */ {{1.0f, 3.0f, 5.4f}, {1.0f, 0.6f, 0.4f}, {0.9f, 0.4f, 0.25f}, 12.0f, 0.97f, 0.5f},
    /* CELESTA */ {{1.0f, 4.0f, 9.9f}, {1.0f, 0.5f, 0.2f}, {1.3f, 0.35f, 0.15f}, 0.0f, 0.95f, 0.5f},
    /* WINGS   */ {{1.0f, 2.0f, 3.0f}, {1.0f, 0.4f, 0.2f}, {1.2f, 0.7f, 0.4f}, 0.0f, 0.95f, 0.6f},
};

static void angel_block(const Blk *b) { (void)b; }

static void angel_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0xA17E1000u + v->idx * 4093u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 6; i++)
            v->ph[i] = 0.0f;
        v->ph[5] = v->r1;
        for (i = 0; i < 14; i++)
            v->s[i] = 0.0f;
    }
    v->s[0] = v->s[1] = v->s[2] = v->s[4] = v->s[5] = 1.0f;     /* a new pluck: the partials, halo and click start full */
}

static void angel_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const AAlgo *A = &AA[b->algo];
    int algo = b->algo, i, j;
    f32 shine = b->k[0], halo = b->k[1], air = b->k[3];
    f32 fcl = air < 0.5f ? 400.0f * exp2fx(7.86f * air) : 6100.0f * exp2fx(2.78f * (air - 0.5f));   /* AIR: the tone's low-pass, 0.4 .. 6.1 .. 16 kHz, an octave-even travel */
    f32 ds = exp2fx((b->k[2] - 0.5f) * 4.0f), pitch = v->pitch + b->bend + A->tr, age = v->age;
    f32 f0, d[3], g[3], w[3], sm = 0.1f + 1.8f * shine, hd, hw, hg, kl = 1.0f - exp2fx(-9.0647f * fcl * b->isr), ck = 0.5f * air + 0.05f;
    f32 p[6], s0 = v->s[0], s1 = v->s[1], s2 = v->s[2], sw = v->s[3], hs = v->s[4], cl = v->s[5], lp = v->s[6], w1 = v->s[7], w2 = v->s[8];
    f32 wh = 0.0f, trm = 0.0f, idx = 0.0f;

    for (j = 0; j < 6; j++)
        p[j] = v->ph[j];
    if (algo == 2) pitch += 0.12f * tsin(p[5]);                                    /* HALO: a slow breath of vibrato */
    if (algo == 3) pitch += 0.7f * exp2fx(-age * 3.0f);                           /* ORBIT: the doppler glide down */
    f0 = mtof(pitch) * b->isr;
    for (j = 0; j < 3; j++) {
        d[j] = f0 * A->r[j];
        g[j] = exp2fx(-1.442695f / (A->t[j] * ds * b->sr));
        w[j] = A->a[j] * (j ? sm : 1.0f);
        if (d[j] > 0.4f) w[j] = 0.0f;
    }
    if (algo == 4) {                                                              /* SIGNAL: the ping's index, falling with the ring */
        idx = (0.4f + 3.0f * shine) * VEL_FM(v);
        idx = minf(idx, maxf(0.03f, (0.45f / (A->r[1] * maxf(f0, 1.0e-4f)) - 1.0f) * 0.159f));   /* (and kept to what fits under Nyquist: no fold-back high up) */
    }
    if (algo == 3) trm = 0.4f * sat(age * 1.5f);
    if (algo == 7) wh = 3.0f * (0.3f + air) * age * 4.0f * exp2fx(-age * 3.6f);   /* WINGS: air rushing past */
    hd = 0.003f + 0.004f * halo;
    hg = exp2fx(-1.442695f / (2.0f * ds * b->sr));
    hw = A->hw * halo * 0.5f;
    for (i = 0; i < n; i++) {
        f32 x, nz = noise_s(&v->u[0]), o;
        if (algo == 4)
            x = w[0] * s0 * tsin(p[0] + idx * s1 * tsin(p[1])) + w[2] * s2 * tsin(p[2]);
        else
            x = w[0] * s0 * tsin(p[0]) + w[1] * s1 * tsin(p[1]) + w[2] * s2 * tsin(p[2]);
        if (trm > 0.0f) x *= 1.0f - trm * (0.5f + 0.5f * tsin(p[5] * 4.0f));
        o = hw * sw * hs * (tsin(p[3]) + tsin(p[4]) + 0.3f * tsin(p[3] + p[3]));     /* the choir: a detuned pair */
        x += o + nz * cl * ck;
        w1 += 0.05f * (nz - w1);
        w2 += 0.012f * (nz - w2);
        x += (w1 - w2) * wh;
        lp += kl * (x - lp);
        out[i] = lp * A->lev;
        s0 *= g[0]; s1 *= g[1]; s2 *= g[2];
        hs *= hg;
        cl *= 0.88f;
        sw += (1.0f - sw) * 0.00015f;
        p[0] += d[0]; p[1] += d[1]; p[2] += d[2];
        p[3] += f0 * (1.0f + hd); p[4] += f0 * (1.0f - hd);
        p[5] += (algo == 3 ? 5.0f : 5.5f) * b->isr * (algo == 3 ? 1.0f : 1.0f);
        for (j = 0; j < 6; j++)
            if (p[j] >= 1.0f) p[j] -= (f32)ifloor(p[j]);
    }
    for (j = 0; j < 6; j++)
        v->ph[j] = p[j];
    v->s[0] = s0; v->s[1] = s1; v->s[2] = s2; v->s[3] = sw; v->s[4] = hs; v->s[5] = cl; v->s[6] = lp; v->s[7] = w1; v->s[8] = w2;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define NRING 4
#define NFEA 10
#define NSTAR 36
static struct { f32 x, y, age; } ring[NRING];
static struct { f32 x, y, vx, ph, life; } fea[NFEA];
static f32 wf, wfv, hl, sx, sy, facc, ssp[NVOICE], hsa[8], hsp[8];
static uint32_t seen_n, sn[NVOICE];
static int ring_i, inited;

/* the constellation: two little dippers */
static const f32 CON[] = {24.0f, 40.0f, 44.0f, 30.0f, 62.0f, 44.0f, 78.0f, 28.0f, 168.0f, 34.0f, 188.0f, 52.0f, 206.0f, 36.0f, 220.0f, 56.0f};

static APART void star_xy(int i, f32 *x, f32 *y)
{
    uint32_t h = (uint32_t)(i + 1) * 2654435761u;
    *x = 6.0f + (f32)((h >> 8) & 255u) * (228.0f / 256.0f);
    *y = 4.0f + (f32)((h >> 18) & 255u) * (150.0f / 256.0f);
}

static APART void stars(int algo, f32 t, f32 shine, const Vis *vis)
{
    int i, nt = algo == 5 ? 14 : (int)(shine * 6.0f);
    for (i = 0; i < NSTAR; i++) {
        f32 x, y, a = 0.5f, r = i % 7 == 0 ? 1.5f : 0.9f;
        star_xy(i, &x, &y);
        if (i < nt) a = 0.25f + 0.65f * (0.5f + 0.5f * sin_turns(t * (0.25f + 0.06f * (f32)i) + (f32)i * 0.37f));
        g_disc(x, y, r, a);
    }
    if (algo == 5) {                             /* STARS: the dippers, and a star lights up for every note */
        for (i = 0; i < 3; i++) g_line(CON[i * 2], CON[i * 2 + 1], CON[i * 2 + 2], CON[i * 2 + 3], 1.0f, 0.3f);
        for (i = 4; i < 7; i++) g_line(CON[i * 2], CON[i * 2 + 1], CON[i * 2 + 2], CON[i * 2 + 3], 1.0f, 0.3f);
        for (i = 0; i < 8; i++) g_disc(CON[i * 2], CON[i * 2 + 1], 1.8f, 0.8f);
        for (i = 0; i < NVOICE; i++)
            if (vis->v[i].on && ssp[i] > 0.02f) {
                f32 x, y;
                star_xy(vis->v[i].note % NSTAR, &x, &y);
                g_line(x - 6.0f * ssp[i], y, x + 6.0f * ssp[i], y, 1.2f, ssp[i]);
                g_line(x, y - 6.0f * ssp[i], x, y + 6.0f * ssp[i], 1.2f, ssp[i]);
            }
    }
}

static APART void planet(int algo, f32 dt)
{
    int i;
    (void)dt;
    if (algo == 6) {                             /* CELESTA: a red sun rises behind the limb */
        g_glow(168.0f, 178.0f, 50.0f, 0.5f);
        g_disc(168.0f, 178.0f, 20.0f, 0.95f);
        for (i = 0; i < 6; i++) {
            f32 an = -0.5f + 0.08f * (f32)i + 0.04f;
            g_line(168.0f + 26.0f * cos_turns(an), 178.0f + 26.0f * sin_turns(an), 168.0f + 120.0f * cos_turns(an), 178.0f + 120.0f * sin_turns(an), 1.5f, 0.22f);
        }
        g_mode(G_PAINT);
        g_disc(120.0f, 330.0f, 160.0f, 0.0f);
        g_mode(G_MAX);
    }
    g_disc(120.0f, 330.0f, 160.0f, algo == 6 ? 0.1f : 0.14f);
    g_ring(120.0f, 330.0f, 160.0f, 2.5f, 0.75f);
    g_ring(120.0f, 330.0f, 154.0f, 3.0f, 0.25f);
    if (algo == 0)                               /* ANGEL: the night side, its cities lit */
        for (i = 0; i < 14; i++) {
            uint32_t h = (uint32_t)(i + 40) * 2246822519u;
            g_disc(30.0f + (f32)((h >> 8) & 255u) * 0.7f, 214.0f + (f32)((h >> 18) & 31u), 0.9f, 0.55f);
        }
}

static APART void wings(f32 ax, f32 ay, f32 big)
{
    int k, sgn;
    f32 th = clampf(0.1f + 0.08f * wf, 0.02f, 0.3f), L = 26.0f * big;
    for (sgn = -1; sgn <= 1; sgn += 2) {
        f32 sx0 = ax + (f32)sgn * 3.0f, sy0 = ay - 12.0f, q[6];
        for (k = 0; k < 3; k++) {
            f32 an = th - 0.06f * (f32)k, l = L * (1.0f - 0.18f * (f32)k);
            f32 ex = sx0 + (f32)sgn * l * cos_turns(an), ey = sy0 - l * sin_turns(an);
            if (k == 0) { q[2] = ex; q[3] = ey; }
            if (k == 2) { q[4] = ex; q[5] = ey; }
            g_line(sx0, sy0, ex, ey, 3.0f, 0.8f);
        }
        q[0] = sx0; q[1] = sy0;
        g_fill(q, 3, 0.35f);
    }
}

static APART void angel(f32 ax, f32 ay, f32 halo, int algo)
{
    f32 body[8], hy = ay - 19.0f - 1.2f * wf;
    wings(ax, ay, algo == 7 ? 1.7f : 1.0f);
    body[0] = ax - 6.0f; body[1] = ay; body[2] = ax + 6.0f; body[3] = ay; body[4] = ax + 3.0f; body[5] = ay - 14.0f; body[6] = ax - 3.0f; body[7] = ay - 14.0f;
    g_fill(body, 4, 0.9f);
    g_line(ax - 3.0f, ay - 11.0f, ax - 8.0f, ay - 3.0f, 2.5f, 0.9f);
    g_line(ax + 3.0f, ay - 11.0f, ax + 8.0f, ay - 3.0f, 2.5f, 0.9f);
    g_line(ax - 2.0f, ay, ax - 3.0f, ay + 10.0f, 3.0f, 0.9f);         /* legs dangling over the bus */
    g_line(ax + 2.0f, ay, ax + 3.0f, ay + 10.0f, 3.0f, 0.9f);
    g_disc(ax, hy, 5.5f, 1.0f);
    g_ellipse(ax, hy - 10.0f, 6.0f + 5.0f * halo + 3.0f * hl, 2.0f + 1.2f * halo, 1.3f, 0.55f + 0.4f * hl);
    g_glow(ax, hy - 10.0f, 12.0f + 14.0f * halo, 0.18f * halo + 0.3f * hl);
}

static APART void satellite(f32 shine, f32 t)
{
    int s, i;
    for (s = -1; s <= 1; s += 2) {
        f32 x0 = sx + (f32)s * 20.0f, x1 = sx + (f32)s * 60.0f, lx = s < 0 ? x1 : x0, q[8];
        g_line(sx + (f32)s * 16.0f, sy, x0, sy, 2.0f, 0.9f);
        g_rect(lx, sy - 6.0f, 40.0f, 12.0f, 0.22f);
        q[0] = lx; q[1] = sy - 6.0f; q[2] = lx + 40.0f; q[3] = sy - 6.0f; q[4] = lx + 40.0f; q[5] = sy + 6.0f; q[6] = lx; q[7] = sy + 6.0f;
        g_poly(q, 4, 1, 1.2f, 0.8f);
        for (i = 1; i < 4; i++) g_line(lx + 10.0f * (f32)i, sy - 6.0f, lx + 10.0f * (f32)i, sy + 6.0f, 1.0f, 0.4f);
        g_line(lx, sy, lx + 40.0f, sy, 1.0f, 0.4f);
    }
    g_rect(sx - 16.0f, sy - 9.0f, 32.0f, 18.0f, 0.35f);
    {
        f32 q[8] = {sx - 16.0f, sy - 9.0f, sx + 16.0f, sy - 9.0f, sx + 16.0f, sy + 9.0f, sx - 16.0f, sy + 9.0f};
        g_poly(q, 4, 1, 1.5f, 0.9f);
    }
    g_line(sx - 16.0f, sy + 3.0f, sx + 16.0f, sy + 3.0f, 1.0f, 0.5f);
    g_disc(sx + 9.0f, sy + 6.0f, 1.3f, 0.9f);
    g_line(sx + 9.0f, sy - 9.0f, sx + 9.0f, sy - 16.0f, 1.5f, 0.9f);        /* the dish */
    g_arc(sx + 9.0f, sy - 16.0f, 7.0f, 0.375f - 0.17f, 0.375f + 0.17f, 2.0f, 1.0f);
    g_line(sx + 9.0f, sy - 16.0f, sx + 17.0f, sy - 24.0f, 1.0f, 0.8f);
    g_disc(sx + 17.0f, sy - 24.0f, 1.6f, 1.0f);
    for (i = 0; i < 3; i++) {                    /* SHINE: glints on the panels */
        f32 a = shine * sat(sin_turns(t * 0.3f + (f32)i * 0.33f) * 3.0f - 1.2f), gx = sx + (f32)(i - 1) * 40.0f, gy = sy - 3.0f + 4.0f * (f32)(i & 1);
        if (a < 0.03f) continue;
        g_line(gx - 5.0f * a - 1.0f, gy, gx + 5.0f * a + 1.0f, gy, 1.2f, a);
        g_line(gx, gy - 5.0f * a - 1.0f, gx, gy + 5.0f * a + 1.0f, 1.2f, a);
    }
}

/* the battery: the satellite's solar cells, lit from the bus outward, four a side. On USB power a light runs
 * along them; on a low battery the lit ones blink */
static APART void cells(const Vis *vis)
{
    f32 n = 4.0f * sat(vis->batt), k = batt_blink(vis);
    int s, i, run = (int)(vis->t * 6.0f) % 6;
    if (vis->batt < 0.0f) return;
    for (s = -1; s <= 1; s += 2)
        for (i = 0; i < 4; i++) {
            f32 x = sx + (s < 0 ? -30.0f - 10.0f * (f32)i : 20.0f + 10.0f * (f32)i), lit = sat(n - (f32)i), a;
            if (!i) lit = maxf(lit, 0.6f);                /* (one is left to blink when empty) */
            a = 0.85f * sat(lit * 1.5f) * k;
            if (vis->batt_usb) a = i == run ? 1.0f : a * 0.6f;
            if (a > 0.05f) g_rect(x + 2.0f, sy - 4.0f, 6.0f, 8.0f, a);
        }
}

static SMALL void angel_draw(const Vis *vis)
{
    int algo = vis->algo, i, nf;
    f32 dt = vis->dt, t = vis->t, shine = vis->k[0], halo = vis->k[1], dec = vis->k[2], air = vis->k[3];
    f32 life = 0.8f + 2.0f * dec, hwid = algo == 4 ? 0.2f : 0.11f, lev;
    uint32_t *r = vis->rng;

    if (vis->fresh || !inited) {
        inited = 1;
        for (i = 0; i < NRING; i++) ring[i].age = 9.0f;
        for (i = 0; i < NFEA; i++) fea[i].life = 0.0f;
        seen_n = vis->notes;
        wf = wfv = hl = 0.0f;
    }
    sx = 120.0f + 10.0f * sin_turns(t * 0.02f);
    sy = 112.0f + 4.0f * sin_turns(t * 0.05f);
    if (algo == 3) {                             /* ORBIT: round the dotted track */
        f32 ph = t * 0.03f;
        sx = 120.0f + 50.0f * cos_turns(ph);
        sy = 118.0f + 18.0f * sin_turns(ph);
    }
    lev = sat(vis->level * 2.5f);
    hl += (lev - hl) * minf(1.0f, dt * 6.0f);
    spring_z(&wf, &wfv, 0.0f, 16.0f, 0.35f, dt);
    for (i = 0; i < NVOICE; i++) {
        if (vis->v[i].serial != sn[i]) { sn[i] = vis->v[i].serial; ssp[i] = 1.0f; }
        ssp[i] = maxf(0.0f, ssp[i] - dt * 1.4f);
    }
    if (vis->notes != seen_n) {
        seen_n = vis->notes;
        wfv += 6.0f;
        ring[ring_i].x = sx + 17.0f; ring[ring_i].y = sy - 24.0f; ring[ring_i].age = 0.0f;
        ring_i = (ring_i + 1) % NRING;
        for (i = 0; i < NFEA && facc < 3.0f; i++)
            facc += 1.0f;
        facc = 3.0f;
    }

    stars(algo, t, shine, vis);
    planet(algo, dt);
    if (algo == 3)                               /* the orbit's track */
        for (i = 0; i < 32; i++) {
            f32 ph = (f32)i * (1.0f / 32.0f);
            g_disc(120.0f + 50.0f * cos_turns(ph), 118.0f + 18.0f * sin_turns(ph), 0.9f, 0.4f);
        }
    if (algo == 1) {                             /* HARP: eight strings hang from the bus, plucked by the notes */
        f32 want[8] = {0};
        int j, k;
        for (i = 0; i < NVOICE; i++)
            if (vis->v[i].on) {
                int s = ((int)(vis->v[i].pitch + 0.5f) % 8 + 8) % 8;
                want[s] = maxf(want[s], vis->v[i].env);
            }
        for (i = 0; i < 8; i++) {
            f32 xy[10], x0 = sx - 14.0f + 4.0f * (f32)i, y0 = sy + 9.0f, len = 52.0f - 2.0f * (f32)i;
            hsa[i] += (want[i] - hsa[i]) * minf(1.0f, dt * (want[i] > hsa[i] ? 40.0f : 5.0f));
            hsp[i] = fractf(hsp[i] + dt * (2.0f + 0.3f * (f32)i));
            for (j = 0; j < 5; j++) {
                f32 u = (f32)j * 0.25f;
                xy[2 * j] = x0 + hsa[i] * 5.0f * sin_turns(u * 0.5f) * cos_turns(hsp[i]);
                xy[2 * j + 1] = y0 + len * u;
            }
            k = hsa[i] > 0.02f;
            g_poly(xy, 5, 0, 1.0f, 0.3f + 0.6f * sat(hsa[i] * 3.0f) * (f32)k);
        }
    }
    if (algo == 2) {                             /* HALO: a great ring turns round the bus */
        g_ring(sx, sy - 12.0f, 56.0f + 6.0f * hl, 1.8f, 0.3f + 0.4f * halo);
        g_ring(sx, sy - 12.0f, 66.0f + 8.0f * hl, 1.0f, 0.2f + 0.3f * halo);
        for (i = 0; i < 6; i++) {
            f32 an = t * 0.03f + (f32)i * (1.0f / 6.0f);
            g_disc(sx + (56.0f + 6.0f * hl) * cos_turns(an), sy - 12.0f + (56.0f + 6.0f * hl) * sin_turns(an), 2.0f, 0.5f + 0.5f * halo);
        }
    }
    satellite(shine, t);
    cells(vis);
    angel(sx - 4.0f, sy - 9.0f, halo, algo);

    /* the signal rings: arcs leaving the dish; SIGNAL keeps a pair going */
    for (i = 0; i < NRING; i++) {
        f32 p;
        ring[i].age += dt;
        p = ring[i].age / life;
        if (p >= 1.0f) continue;
        g_arc(ring[i].x, ring[i].y, 6.0f + 90.0f * ease_out(p), -0.125f - hwid, -0.125f + hwid, 1.5f, 0.8f * (1.0f - p));
    }
    if (algo == 4)
        for (i = 0; i < 2; i++) {
            f32 p = fractf(t * 0.4f + (f32)i * 0.5f);
            g_arc(sx + 17.0f, sy - 24.0f, 6.0f + 90.0f * p, -0.125f - hwid, -0.125f + hwid, 1.2f, 0.4f * (1.0f - p));
        }

    /* feathers: shed by the wings on a note and now and then between */
    nf = (algo == 7 ? 4 : 2) + (int)(air * 7.0f);
    facc += dt * (0.4f + 2.0f * air);
    for (i = 0; i < NFEA; i++) {
        f32 an;
        if (fea[i].life <= 0.0f) {
            if (facc >= 1.0f && i < nf) {
                f32 side = rng_s(r) < 0.0f ? -1.0f : 1.0f;
                facc -= 1.0f;
                fea[i].x = sx - 4.0f + side * (10.0f + 14.0f * rng_f(r)); fea[i].y = sy - 22.0f + 8.0f * rng_f(r);
                fea[i].vx = side * (2.0f + 6.0f * rng_f(r)); fea[i].ph = rng_f(r); fea[i].life = 1.0f;
            } else
                continue;
        }
        fea[i].life -= dt / (1.2f + 3.0f * dec);
        fea[i].x += (fea[i].vx + 8.0f * sin_turns(fea[i].ph + t * 0.25f)) * dt;
        fea[i].y += (9.0f + 5.0f * fea[i].ph) * dt;
        if (fea[i].y > 200.0f) fea[i].life = 0.0f;
        an = fea[i].ph + t * 0.3f;
        g_line(fea[i].x - 3.5f * cos_turns(an), fea[i].y - 3.5f * sin_turns(an), fea[i].x + 3.5f * cos_turns(an), fea[i].y + 3.5f * sin_turns(an), 2.0f, 0.85f * sat(fea[i].life * 3.0f));
    }
    if (facc > 3.0f) facc = 3.0f;
}

const InstDef inst_angel = {
    "SERAPH",
    {220, 235, 255},
    {"SHINE", "HALO", "DECAY", "AIR"},
    {"GRACE", "HARP", "HALO", "ORBIT", "SIGNAL", "STARS", "CELESTA", "WINGS"},
    {{50, 40, 50, 50}, 0, {0, 50, 100, 38}, {0, 55, 0, 0}, {14, 3, 22, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.169f,
    angel_block, angel_note, angel_render, 0, angel_draw,
};
