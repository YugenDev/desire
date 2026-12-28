/* h1 - FLY: inspired by "Fly to You" (Caroline Polachek, Desire, I Want to Turn Into You): three voices trading
 * lines, a nylon guitar, a 6 am sky. Each voice is up to three detuned oscillators (a lead and two harmonies)
 * through a lowpass, with breath and a shimmer an octave up; GUITAR is one delay-line string with a few
 * doubling partials, GATE chops the pad at sixteenths of the tempo. The picture is a flight at dawn: cloud
 * bands scrolling in parallax under a low sun, three birds (or paper planes) in formation that bank and climb
 * with the notes, contrails behind them, and a faint subway route across the sky whose stations flash as the
 * flock passes.
 *
 *   K1 AIR     breath and brightness                    haze and wisps of cirrus
 *   K2 TRIO    the two harmonies                        the birds draw apart
 *   K3 GLIDE   the scoop up into each note              longer, swooping contrails
 *   K4 SKY     the shimmer and the vibrato              the sun climbs
 */
#include "internal.h"
#include "dsp.h"
#include "str.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct FA {
    f32 saw, br, cut, tri, iv1, iv2, det, vib, shim, scoop, swell, dec;
    uint8_t ks, gate;
} FA;

static const FA TA[NALGO] = {
    /* FLY    */ {0.40f, 0.50f, 5.0f, 0.60f, 0.0f, 12.0f, 0.004f, 0.25f, 0.30f, 1.0f, 0.0f, 0.0f, 0, 0},
    /* TRIO   */ {0.55f, 0.20f, 5.0f, 1.00f, 4.0f, 7.0f, 0.003f, 0.20f, 0.20f, 0.8f, 0.0f, 0.0f, 0, 0},
    /* DAWN   */ {0.15f, 0.30f, 3.0f, 0.80f, 7.0f, 12.0f, 0.006f, 0.15f, 0.40f, 0.6f, 0.9f, 0.0f, 0, 0},
    /* GUITAR */ {0.00f, 0.50f, 3.0f, 0.40f, 12.0f, 19.0f, 0.002f, 0.00f, 0.25f, 0.5f, 0.0f, 4.0f, 1, 0},
    /* GLIDE  */ {0.50f, 0.30f, 4.0f, 0.50f, 0.0f, -12.0f, 0.005f, 0.30f, 0.20f, 2.4f, 0.0f, 0.0f, 0, 0},
    /* GATE   */ {0.45f, 0.30f, 4.0f, 0.70f, 7.0f, 12.0f, 0.004f, 0.10f, 0.25f, 0.8f, 0.0f, 0.0f, 0, 1},
    /* CLOUD  */ {0.10f, 0.40f, 3.0f, 0.90f, 7.0f, 19.0f, 0.008f, 0.20f, 0.60f, 0.7f, 0.5f, 0.0f, 0, 0},
    /* JET    */ {1.00f, 0.30f, 9.0f, 0.40f, 0.0f, 0.0f, 0.012f, 0.35f, 0.20f, 1.2f, 0.0f, 0.0f, 0, 0},
};
#define GPAT 0xB6DBu                             /* GATE's sixteen steps */

static void fly_note(Voice *v, const Blk *b)
{
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        for (i = 0; i < 5; i++) v->s[i] = 0.0f;
        if (TA[b->algo].ks) {
            f32 *l = ks_line[v->idx][0];
            for (i = 0; i < KS_LEN; i++) l[i] = 0.0f;
            v->q[0] = 0;
        }
    }
    v->ph[1] = v->r1;                            /* the harmonies start anywhere in their cycle */
    v->ph[2] = v->r2;
    v->q[1] = 0;                                 /* (a plucked string's burst starts over) */
    if (!v->u[0]) v->u[0] = 0x5F1D9E3Bu + (uint32_t)v->idx * 7919u;
}

static void fly_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const FA *a = &TA[b->algo];
    f32 air = b->k[0], tri = b->k[1] * a->tri, gl = b->k[2], sky = b->k[3], age = v->age;
    f32 vib = a->vib * (0.2f + sky) * sat(age * 2.0f - 0.4f) * tsin(v->ph[3]);
    f32 p = v->pitch + b->bend + vib - a->scoop * gl * gl * (1.0f + 0.5f * (1.0f - gl)) * 7.0f * exp2fx(-age * (12.0f - 7.0f * gl));
    f32 f = minf(mtof(p) * b->isr, 0.45f), d1, d2, fc, c, s0 = v->s[0], s1 = v->s[1], nl = v->s[2], amp = 1.0f, shim, br, gs = 0.0f, gp = 0.0f;
    int i;
    Str ks;
    f32 *line = ks_line[v->idx][0];
    uint32_t w = v->q[0], pk = v->q[1], len = 0;

    if (n > CTRL) n = CTRL;
    d1 = f * exp2fx(a->iv1 * (1.0f / 12.0f)) * (1.0f + a->det);
    d2 = f * exp2fx(a->iv2 * (1.0f / 12.0f)) * (1.0f - a->det * 1.3f);
    d1 = minf(d1, 0.45f);
    d2 = minf(d2, 0.45f);
    fc = clampf(f * b->sr * a->cut * (0.5f + 2.0f * air), 250.0f, b->sr * 0.4f);
    c = onepole_k(1.0f / (H1_TAU * fc), b->sr);
    if (a->swell > 0.0f) amp = 0.25f + 0.75f * sat(age * a->swell);
    if (a->dec > 0.0f) amp *= exp2fx(-age * a->dec);
    amp *= 0.6f;
    shim = sky * a->shim * (0.6f + 0.4f * tsin(age * 0.8f + v->r1)) * 0.5f;
    br = air * a->br * 0.5f;
    if (a->gate) {
        gp = b->time * b->bpm * (1.0f / 15.0f);
        gs = b->bpm * (1.0f / 15.0f) * b->isr;
    }
    if (a->ks) {
        str_set(&ks, mtof(p), lerpf(0.2f, 0.9f, air), 1.4f, b->sr);
        len = (uint32_t)ks.len;
    }
    for (i = 0; i < n; i++) {
        f32 x, nz = noise_s(&v->u[0]), g = 1.0f;
        x = lerpf(tsin(v->ph[0]), saw_bl(v->ph[0], f), a->saw);
        if (tri > 0.0f) {                        /* TRIO at 0: the harmonies are silent */
            x += lerpf(tsin(v->ph[1]), saw_bl(v->ph[1], d1), a->saw) * tri;
            x += lerpf(tsin(v->ph[2]), saw_bl(v->ph[2], d2), a->saw) * tri;
        }
        x *= 0.5f;
        s0 += c * (x - s0);
        s1 += c * (s0 - s1);
        nl += 0.3f * (nz - nl);
        x = s1 * amp + (nz - nl) * br * (0.3f + 0.7f * v->env);
        if (shim > 0.0f) x += shim * tsin(v->ph[4]);
        if (a->gate) {
            f32 fr = gp - (f32)ifloor(gp);
            g = (GPAT >> (ifloor(gp) & 15)) & 1u ? sat(fr * 14.0f) * sat((1.0f - fr) * 14.0f) : 0.0f;
            gp += gs;
            x *= g;
        }
        if (a->ks) {
            f32 fb = str_back(line, w, &ks, &v->s[3]), e = 0.0f;
            if (pk < len) {
                e = nz * 0.45f * VEL_FM(v);
                pk++;
            }
            line[w & STR_MASK] = fb + e;
            w++;
            x += fb * 1.2f;
        }
        v->ph[0] += f; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
        v->ph[1] += d1; if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
        v->ph[2] += d2; if (v->ph[2] >= 1.0f) v->ph[2] -= 1.0f;
        v->ph[4] += f * 2.0f; if (v->ph[4] >= 1.0f) v->ph[4] -= 1.0f;
        out[i] = x * 3.2f;
    }
    v->ph[3] += 5.2f * b->isr * (f32)n;
    if (v->ph[3] >= 1.0f) v->ph[3] -= 1.0f;
    v->s[0] = s0; v->s[1] = s1; v->s[2] = nl;
    v->q[0] = w & STR_MASK; v->q[1] = pk;
}

static void fly_block(const Blk *b) { (void)b; }

/* ---- picture ---------------------------------------------------------------------------- */
#define NT 18
#define NV 8
/* per algorithm: speed, sun height, paper planes, strings, dashed trails, spread, a fourth cloud band, size */
static const f32 VA[NALGO][NV] = {
    {1.0f, 0.5f, 0, 0, 0, 1.0f, 0.0f, 1.0f},   /* FLY */
    {0.9f, 0.4f, 0, 0, 0, 1.5f, 0.0f, 1.2f},   /* TRIO */
    {0.6f, 1.0f, 0, 0, 0, 1.0f, 0.5f, 1.0f},   /* DAWN */
    {0.8f, 0.5f, 0, 1, 0, 1.0f, 0.0f, 0.9f},   /* GUITAR */
    {1.1f, 0.4f, 0, 0, 0, 1.2f, 0.0f, 1.0f},   /* GLIDE */
    {1.2f, 0.5f, 0, 0, 1, 1.0f, 0.0f, 0.9f},   /* GATE */
    {0.5f, 0.7f, 0, 0, 0, 0.8f, 1.0f, 0.9f},   /* CLOUD */
    {2.4f, 0.4f, 1, 0, 0, 1.0f, 0.0f, 1.1f},   /* JET */
};
static f32 fv[NV], tr[3][NT][2], bd[3][4], hy[3], hv[3], scr, tacc, pop, popv, wing, hit;
static uint32_t seen, tcnt;

/* slow things (knobs and the easing between algorithms) reach the picture in tenths: a value that creeps repaints what it moves on every frame */
static inline f32 q10(f32 x) { return (f32)ifloor(x * 10.0f + 0.5f) * 0.1f; }

static SMALL f32 hsh(uint32_t i, uint32_t l)
{
    i = (i + 4096u) * 2654435761u ^ (l + 1u) * 40503u;
    return (f32)((i ^ (i >> 15)) * 2246822519u >> 24) * (1.0f / 255.0f);
}

/* the top half of a circle as eight points (a cloud's bump: no trig per frame) */
static const f32 HD[8][2] = {{-1.0f, 0.0f}, {-0.901f, -0.4339f}, {-0.6235f, -0.7818f}, {-0.2225f, -0.9749f},
                             {0.2225f, -0.9749f}, {0.6235f, -0.7818f}, {0.901f, -0.4339f}, {1.0f, 0.0f}};
static SMALL void hbump(f32 cx, f32 cy, f32 r, f32 w, f32 a)
{
    f32 q[16];
    int k;
    for (k = 0; k < 8; k++) { q[2 * k] = cx + r * HD[k][0]; q[2 * k + 1] = cy + r * HD[k][1]; }
    if (w > 0.0f) g_poly(q, 8, 0, w, a);         /* its edge */
    else g_fill(q, 8, a);                        /* its body: filled, and a bank's body is only its top (the rest is the rectangle) */
}

static APART void bird(f32 x, f32 y, f32 roll, f32 fl, f32 s, f32 plane, f32 a)
{
    f32 cr = cos_turns(roll), sr = sin_turns(roll), q[8];
    int k;
    if (plane > 0.5f) {                          /* a paper plane, nose on the right */
        q[0] = x + 13.0f * s; q[1] = y - 2.0f * sr * s;
        q[2] = x - 9.0f * s; q[3] = y - 7.0f * s * cr + 5.0f * sr * s;
        q[4] = x - 9.0f * s; q[5] = y + 7.0f * s * cr + 5.0f * sr * s;
        g_fill(q, 3, a * 0.35f);
        g_poly(q, 3, 1, 1.2f, a);
        g_line(x + 13.0f * s, y, x - 9.0f * s, y + 1.5f * s, 1.0f, a * 0.8f);
        return;
    }
    for (k = -1; k <= 1; k += 2) {
        f32 sg = (f32)k;
        q[0] = x; q[1] = y;
        q[2] = x + sg * 6.0f * s * cr; q[3] = y + sg * 6.0f * s * sr - 5.0f * s * fl;
        q[4] = x + sg * 13.0f * s * cr; q[5] = y + sg * 13.0f * s * sr + 3.0f * s * fl;
        g_poly(q, 3, 0, 2.0f, a);
    }
    g_disc(x, y, 1.8f * s, a);
}

/* (hidden) play fast enough for long enough and somebody notices: a mirror comes down, and what is in it
 * has a light bar going */
static f32 fast, fast_t, cop;
static int cop_done;
static uint32_t cop_seen;

static APART void mirror(const Vis *vis)
{
    f32 u, y, q[8];
    int i, side = (int)(vis->t * 5.0f) & 1;
    if (vis->hand != cop_seen) {
        cop_seen = vis->hand;
        if (fast_t > 3.0f)                       /* (ready again once the playing has stopped) */
            cop_done = 0;
        fast_t = 0.0f;
        fast += 1.0f;
        if (fast > 14.0f && !cop_done && EGGS_ON) {         /* a dozen notes a second, kept up for a couple of seconds */
            cop_done = 1;
            cop = 1.0f;
            eng_cue(CUE_TURBO);
        }
    }
    fast_t += vis->dt;
    fast -= fast * minf(1.0f, vis->dt * 0.8f);
    if (cop <= 0.0f)
        return;
    cop -= vis->dt * 0.3f;
    u = cop > 0.88f ? (1.0f - cop) * 8.4f : sat(cop * 6.0f);
    y = -30.0f + 38.0f * smooth01(u);
    g_line(120.0f, -2.0f, 120.0f, y, 2.0f, 0.9f);
    g_mode(G_PAINT);
    g_rect(78.0f, y, 84.0f, 24.0f, 0.0f);
    g_mode(G_MAX);
    g_line(80.0f, y, 160.0f, y, 1.6f, 1.0f); g_line(80.0f, y + 24.0f, 160.0f, y + 24.0f, 1.6f, 1.0f);
    g_arc(80.0f, y + 12.0f, 12.0f, 0.25f, 0.75f, 1.6f, 1.0f); g_arc(160.0f, y + 12.0f, 12.0f, 0.75f, 1.25f, 1.6f, 1.0f);
    q[0] = 104.0f; q[1] = y + 21.0f; q[2] = 136.0f; q[3] = y + 21.0f; q[4] = 132.0f; q[5] = y + 11.0f; q[6] = 108.0f; q[7] = y + 11.0f;
    g_poly(q, 4, 1, 1.2f, 0.9f);                                /* the car behind: nose on */
    g_line(111.0f, y + 11.0f, 113.0f, y + 6.0f, 1.2f, 0.9f); g_line(129.0f, y + 11.0f, 127.0f, y + 6.0f, 1.2f, 0.9f);
    g_line(113.0f, y + 6.0f, 127.0f, y + 6.0f, 1.2f, 0.9f);
    g_disc(108.5f, y + 16.0f, 2.2f, 1.0f); g_disc(131.5f, y + 16.0f, 2.2f, 1.0f);
    for (i = 0; i < 2; i++) {                    /* its bar: one side, then the other, and the light it throws */
        f32 x = i ? 121.0f : 113.0f, on = i == side ? 1.0f : 0.15f;
        g_rect(x, y + 2.5f, 6.0f, 3.0f, on);
        if (i == side)
            g_glow(x + 3.0f + (i ? 18.0f : -18.0f), y + 8.0f, 26.0f, 0.5f);
    }
}

/* the battery: the flight's fuel gauge, top left: the needle from empty (west) to full (east). On USB power
 * a light goes round the dial (refuelling); on a low battery needle and empty mark blink */
static APART void fuel(const Vis *vis)
{
    const f32 x = 24.0f, y = 26.0f, r = 16.0f;
    f32 b = sat(vis->batt), k = batt_blink(vis), an;
    int i;
    if (vis->batt < 0.0f) return;
    g_mode(G_PAINT); g_disc(x, y, r + 5.0f, 0.0f); g_mode(G_MAX);
    g_arc(x, y, r, 0.5f, 1.0f, 1.4f, 0.6f);
    for (i = 0; i <= 4; i++) {
        an = 0.5f + 0.125f * (f32)i;
        g_line(x + (r - 4.0f) * cos_turns(an), y + (r - 4.0f) * sin_turns(an), x + r * cos_turns(an), y + r * sin_turns(an), 1.2f, 0.7f);
    }
    g_arc(x, y, r + 2.5f, 0.5f, 0.6f, 2.0f, k);           /* the reserve */
    an = 0.53f + 0.44f * b;
    g_line(x, y, x + (r - 3.0f) * cos_turns(an), y + (r - 3.0f) * sin_turns(an), 2.2f, k);
    g_disc(x, y, 2.6f, 1.0f);
    if (vis->batt_usb) {
        an = 0.5f + 0.4f * (f32)((int)(vis->t * 8.0f) % 6) * 0.2f;
        g_arc(x, y, r, an, an + 0.1f, 3.5f, 1.0f);
    }
}

static SMALL void fly_draw(const Vis *vis)
{
    f32 dt = vis->dt, t = vis->t, air = q10(vis->k[0]), tri = q10(vis->k[1]), gl = q10(vis->k[2]), sky = q10(vis->k[3]), lev = sat(vis->level * 3.0f);
    f32 fq[NV], want, sp, sz, spd, vs, q, sx, sy, route[20], lq, pq;
    int tick, stp;
    int i, j, k, m;

    if (vis->fresh) {
        seen = vis->notes;
        for (j = 0; j < NV; j++) fv[j] = VA[vis->algo][j];
        for (i = 0; i < 3; i++) {
            hy[i] = 112.0f; hv[i] = 0.0f;
            for (j = 0; j < NT; j++) { tr[i][j][0] = 150.0f - (f32)j * 4.0f; tr[i][j][1] = 112.0f; }
        }
        pop = popv = hit = fast = fast_t = cop = tacc = 0.0f;
        tcnt = 0;
        cop_done = 0;
        cop_seen = vis->hand;
    }
    for (j = 0; j < NV; j++) fv[j] += (VA[vis->algo][j] - fv[j]) * minf(1.0f, dt * 4.0f);
    if (vis->notes != seen) { seen = vis->notes; popv += 3.0f; }
    spring_z(&pop, &popv, 0.0f, 14.0f, 0.35f, dt);
    for (j = 1; j < NV; j++) fq[j] = q10(fv[j]);
    spd = fv[0] * (1.0f + 1.5f * lev);
    scr += dt * 22.0f * spd;
    wing = fractf(wing + dt * (3.0f + 5.0f * lev + 5.0f * absf(pop)));   /* (kept in a turn: float precision over hours) */
    sp = (0.3f + 0.9f * tri) * fq[5];
    sz = fq[7] * 1.5f;
    want = clampf((vis->last_pitch - 65.0f) * (1.0f / 13.0f), -1.0f, 1.0f);
    for (i = 0; i < 3; i++) {
        f32 off = i == 0 ? 0.0f : (i == 1 ? -16.0f : 16.0f) * sp;
        spring_z(&hy[i], &hv[i], 112.0f - want * 44.0f + off, 7.0f - (f32)i + 3.0f * gl, 0.45f - 0.25f * gl, dt);
    }

    /* the sun, low, and the haze round it */
    lq = (f32)ifloor(lev * 4.0f) * 0.25f;        /* the light follows the level in a few steps: a glow that changes every frame repaints its whole disc */
    pq = (f32)ifloor(pop * 2.0f) * 0.5f;
    sx = 78.0f; sy = 158.0f - (14.0f + 38.0f * sky) * fq[1] - 10.0f * sky;
    g_mode(G_ADD);
    g_glow(sx, sy, 30.0f + 20.0f * sky, 0.35f + 0.3f * sky + 0.2f * lq);
    g_glow(120.0f, 184.0f, 38.0f, 0.15f + 0.4f * air);
    g_mode(G_MAX);
    g_disc(sx, sy, 15.0f + 6.0f * sky, 0.9f);
    g_ring(sx, sy, 22.0f + 8.0f * sky + 4.0f * pq, 1.0f, 0.4f);

    /* cirrus: wisps of AIR (they drift in steps: still between them) */
    for (i = 0; i < 4; i++) {
        f32 u = hsh((uint32_t)i, 9u), wx = 240.0f - (f32)ifloor(fractf(scr * 0.012f * (0.5f + u) + u * 3.0f) * 32.0f) * (340.0f / 32.0f), wy = 30.0f + 70.0f * u;
        g_line(wx, wy, wx + 30.0f + 50.0f * air, wy - 2.0f, 1.0f, (0.1f + 0.35f * air) * (0.6f + 0.4f * u));
    }

    /* the subway route, and its stations */
    q = (f32)ifloor(scr * 0.35f * (1.0f / 30.0f) * 4.0f) * 0.25f;   /* stepped drift: still between steps */
    k = ifloor(q);
    for (j = 0; j < 10; j++) {
        route[2 * j] = ((f32)j - (q - (f32)k)) * 30.0f - 15.0f;
        route[2 * j + 1] = 58.0f + 14.0f * clampf(sin_turns((f32)(k + j) * 0.055f) * 2.2f, -1.0f, 1.0f);
    }
    g_poly(route, 10, 0, 1.0f, 0.22f);
    for (j = 0; j < 10; j++) {
        f32 dx = absf(route[2 * j] - 150.0f);
        if (((k + j) % 3 + 3) % 3) continue;
        if (dx < 14.0f) hit = 1.0f;
        g_ring(route[2 * j], route[2 * j + 1], 3.5f + (dx < 14.0f ? 5.0f * (1.0f - dx * (1.0f / 14.0f)) : 0.0f), 1.0f, dx < 14.0f ? 1.0f : 0.4f);
    }

    /* the strings of GUITAR across the sky */
    if (fq[3] > 0.05f)
        for (i = 0; i < 6; i++) {
            f32 y0 = 14.0f + 9.0f * (f32)i, xy[10];
            for (j = 0; j < 5; j++) {
                xy[2 * j] = (f32)j * 60.0f;
                xy[2 * j + 1] = y0 + (j == 0 || j == 4 ? 0.0f : 4.0f * pop * tsin(t * (3.0f + (f32)i) + (f32)j * 0.3f));
            }
            g_poly(xy, 5, 0, 1.0f, 0.18f * fq[3]);
        }

    /* the cloud bands, far to near, each slower to pass the nearer it is */
    for (i = 0; i < 4; i++) {
        f32 r = 9.0f + 5.0f * (f32)i, gap = r * 2.3f, y0 = 160.0f + 22.0f * (f32)i, qq = (f32)ifloor(scr * (0.25f + 0.5f * (f32)i) / gap * 4.0f) * 0.25f;
        f32 a = (0.85f - 0.2f * (f32)i) * (0.6f + 0.4f * air) * (i == 3 ? fq[6] : 1.0f);
        int b0 = ifloor(qq);
        if (a < 0.03f) continue;
        for (j = 0; j < 2; j++) {                /* the bank's body first (it hides what is behind), then its edge */
            g_mode(j ? G_MAX : G_PAINT);
            if (!j) g_rect(0.0f, y0 + 2.0f, 240.0f, i < 3 ? 22.0f : 76.0f, 0.05f + 0.06f * (f32)(3 - i));
            for (k = -1; (f32)k * gap < 250.0f; k++) {
                f32 h = hsh((uint32_t)(b0 + k), (uint32_t)i), cx = ((f32)k - (qq - (f32)b0)) * gap, rr = r * (0.75f + 0.5f * h), cy = y0 + (h - 0.5f) * 6.0f;
                if (!j) { if (i > 2) hbump(cx, cy, rr, 0.0f, 0.05f + 0.06f * (f32)(3 - i)); }
                else hbump(cx, cy, rr, 1.6f + 0.5f * (f32)i, a);
            }
        }
    }

    /* the flock: contrails first, then birds over them */
    vs = 110.0f * spd;
    tacc += dt;
    tick = tacc >= 0.045f || vis->fresh;         /* the flock and its trails move 20 times a second: a bird that moves every frame repaints its tiles every frame */
    if (tick) tcnt ^= 1u;
    for (i = 0; i < 3; i++) {
        f32 bx = i ? 150.0f - 26.0f * sp : 150.0f;
        if (tick) {
            if (tcnt)                            /* (a new point every other tick, as before: 0.1 s) */
                for (j = NT - 1; j > 0; j--) { tr[i][j][0] = tr[i][j - 1][0]; tr[i][j][1] = tr[i][j - 1][1]; }
            for (j = 1; j < NT; j++) tr[i][j][0] -= vs * tacc;
            tr[i][0][0] = bx; tr[i][0][1] = hy[i];
            bd[i][0] = bx; bd[i][1] = hy[i]; bd[i][2] = clampf(-hv[i] * 0.0025f, -0.12f, 0.12f);   /* (and the bird: where, banked, wings) */
            bd[i][3] = (f32)ifloor(tsin(wing + 0.17f * (f32)i) * (0.4f + 0.6f * sat(lev * 2.0f + absf(pop))) * 4.0f + 0.5f) * 0.25f;
        }
        m = 7 + (int)(gl * 11.0f);
        if (m > NT - 1) m = NT - 1;   /* j + 3 indexes the trail: keep it inside */
        stp = fq[4] > 0.5f ? 3 : 6;               /* a trail in long strokes (dashes need short ones): fewer beams to draw */
        for (j = 0; j + stp <= m; j += stp) {
            f32 u0 = 1.0f - (f32)j / (f32)m, u1 = 1.0f - (f32)(j + stp) / (f32)m;
            if (fq[4] > 0.5f && (((j / stp) + (int)(vis->beat * 4.0f)) & 1)) continue;
            g_beam(tr[i][j][0], tr[i][j][1], tr[i][j + stp][0], tr[i][j + stp][1], 1.0f + 3.0f * u0, 1.0f + 3.0f * u1, 0.9f * u0, 0.9f * u1, 0.5f);
        }
    }
    if (tick) tacc = 0.0f;

    for (i = 0; i < 3; i++)
        bird(bd[i][0], bd[i][1], bd[i][2], bd[i][3], sz, fq[2], 1.0f);
    fuel(vis);
    mirror(vis);
}

const InstDef inst_fly = {
    "AIRBORNE",
    {150, 170, 255},
    {"AIR", "TRIO", "GLIDE", "SKY"},
    {"SOAR", "TRIO", "DAWN", "GUITAR", "GLIDE", "GATE", "CLOUD", "JET"},
    {{50, 60, 40, 50}, 0, {4, 50, 70, 60}, {0, 55, 0, 0}, {20, 4, 50, 55}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    fly_block, fly_note, fly_render, 0, fly_draw,
};
