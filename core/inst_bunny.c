/* BUNNY: inspired by "Bunny Is a Rider" (Caroline Polachek, Desire, I Want to Turn Into You): a whistled hook, scorching
 * bass, a production that is twitchy and smooth. One voice chain for every algorithm: sine, saw, pulse, sub or FM, a
 * little drive, a resonant low-pass with a snappy envelope, breath, a shimmer an octave and a fifth up, and a gate that
 * stutters. The picture is the video: a dim labyrinth of cardboard boxes with taped labels ("the storage facility of my
 * mind"), the camera led forward through it by a flashlight, and a small bunny that hops ahead with every note.
 * A hidden thing is ported from PIP's slot: eight notes rising, in a run, and one up.
 *
 *   K1 BREATH  air in the sound                        mist in the corridor
 *   K2 BITE    drive, resonance, filter                sharper, brighter edges
 *   K3 TWITCH  pitch blips and a stuttering gate       the camera and the boxes shake
 *   K4 SUN     shimmer and brightness                  a wider torch, a bigger light at the end
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct BAlgo {
    f32 w, sw, sq, sb, fm, rat;                  /* sine, saw pair, pulse, sub octave, FM and its modulator ratio */
    f32 oct, cut, env, fe, q, drv;               /* octave; low-pass Hz, its envelope in octaves and rate; Q; drive */
    f32 dec, vib, sc, nz, gd, gr;                /* amp decay s (0 = held); vibrato st; scoop st; breath; gate depth, Hz */
} BAlgo;

static const BAlgo BA[NALGO] = {
    {1.0f, 0, 0, 0, 0, 0, 0, 6000.0f, 0, 0, 0.7f, 0, 0, 0.30f, -2.0f, 0.25f, 0.5f, 7.0f},                       /* WHISTLE */
    {0.8f, 0, 0, 0.7f, 0, 0, 0, 6000.0f, 0, 0, 0.7f, 0, 0, 0.25f, -1.5f, 0.15f, 0.5f, 6.0f},                    /* RIDER */
    {0, 0.8f, 0.5f, 0.5f, 0, 0, -1.0f, 260.0f, 4.5f, 10.0f, 3.5f, 2.0f, 1.3f, 0, 0, 0.35f, 0.5f, 5.0f},         /* BASS */
    {0, 0.2f, 1.0f, 0.3f, 0, 0, -1.0f, 380.0f, 3.8f, 16.0f, 2.2f, 1.5f, 0.25f, 0, 0, 0.5f, 0.6f, 9.0f},         /* SLAP */
    {0.2f, 0.5f, 0.7f, 0, 0, 0, 0, 2200.0f, 2.5f, 18.0f, 1.5f, 1.0f, 0.14f, 0, 0, 0.3f, 0.9f, 12.0f},           /* TWITCH */
    {0, 0, 0, 0, 1.0f, 1.41f, 0, 8000.0f, 0, 0, 0.8f, 0, 1.0f, 0, 0, 0.2f, 0.5f, 6.0f},                         /* CARIB */
    {0.25f, 0, 0.9f, 0.3f, 0, 0, 0, 700.0f, 1.0f, 3.0f, 4.0f, 1.0f, 0, 0, 0, 0.3f, 0.7f, 2.5f},                 /* MAZE */
    {0.4f, 0.7f, 0.2f, 0, 0, 0, 1.0f, 2600.0f, 3.0f, 9.0f, 1.0f, 0.5f, 0.4f, 0, 0, 0.3f, 0.5f, 8.0f},           /* SUMMER */
};

static void bunny_block(const Blk *b) { (void)b; }

static void bunny_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0xB0A1E5u + v->idx * 7919u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 6; i++)
            v->ph[i] = 0.0f;
        v->s[0] = v->s[1] = v->s[2] = v->s[4] = 0.0f;
    }
    v->s[3] = 0.75f;                             /* the gate starts open */
}

static void bunny_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const BAlgo *a = &BA[b->algo];
    f32 age = v->age, bre = b->k[0], bite = b->k[1], twi = b->k[2], sun = b->k[3], isr = b->isr;
    f32 semi = v->pitch + b->bend + 12.0f * a->oct + a->sc * exp2fx(-age * 12.0f);
    f32 blip = (v->r1 - 0.5f) * 14.0f * twi * exp2fx(-age * 40.0f), f, f3, fm, idx, am, dam, g, nrm, bn, grate, gdep, fc;
    Svf sv;
    int i;
    if (a->vib > 0.0f) semi += a->vib * tsin(v->s[4]) * sat(age * 3.0f - 0.6f);
    v->s[4] = fractf(v->s[4] + 5.5f * (f32)n * isr);
    f = minf(mtof(semi + blip) * isr, 0.2f);
    f3 = f * 1.0058f;
    fm = f * a->rat;
    idx = a->fm * (0.3f + 2.2f * sun) * (0.25f + 0.75f * exp2fx(-age * 6.0f));
    am = a->dec > 0.0f ? exp2fx(-age * 1.4427f / a->dec) : 1.0f;
    dam = (a->dec > 0.0f ? exp2fx(-(age + (f32)n * isr) * 1.4427f / a->dec) : 1.0f) - am;
    dam /= (f32)n;
    fc = a->cut * exp2fx(clampf((bite - 0.5f) * 3.0f + sun + a->env * (0.5f + bite) * exp2fx(-age * a->fe * 1.4427f), -3.0f, 4.0f));
    svf_set(&sv, fc, a->q * (0.8f + 0.8f * bite), isr);
    g = 1.0f + a->drv * (0.5f + bite) + 3.5f * bite * bite;
    nrm = 1.0f / (1.0f + 0.5f * (g - 1.0f));
    bn = bre * (0.1f + a->nz) * 0.5f;
    grate = a->gr * (0.6f + 0.8f * twi) * isr;
    gdep = a->gd * twi;
    for (i = 0; i < n; i++) {
        f32 x = 0.0f, lp, bp, y, gate, nz;
        if (a->w > 0.0f) x += a->w * tsin(v->ph[0]);
        if (a->sw > 0.0f) x += a->sw * 0.5f * (saw_bl(v->ph[0], f) + saw_bl(v->ph[3], f3));
        if (a->sq > 0.0f) x += a->sq * 0.6f * pulse_bl(v->ph[0], f, 0.5f);
        if (a->sb > 0.0f) x += a->sb * tsin(v->ph[1]);
        if (a->fm > 0.0f) x += tsin(v->ph[0] + idx * tsin(v->ph[2]));
        SVF_TICK(sv, v->s, softclip(x * g) * nrm, lp, bp);
        nz = noise_s(&v->u[0]);
        y = lp + bn * (nz - v->s[2]) + sun * 0.3f * (tsin(v->ph[4]) + 0.6f * tsin(v->ph[5]));
        v->s[2] += (nz - v->s[2]) * 0.4f;
        gate = 1.0f - gdep * sat(0.5f + 1.5f * tsin(v->s[3]));
        v->s[3] += grate;
        if (v->s[3] >= 1.0f) v->s[3] -= 1.0f;
        out[i] = y * gate * am * 0.6f;
        am += dam;
        v->ph[0] += f;  if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
        v->ph[1] += f * 0.5f;  if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
        v->ph[2] += fm;  if (v->ph[2] >= 1.0f) v->ph[2] -= 1.0f;
        v->ph[3] += f3;  if (v->ph[3] >= 1.0f) v->ph[3] -= 1.0f;
        v->ph[4] += f * 2.0f;  if (v->ph[4] >= 1.0f) v->ph[4] -= 1.0f;
        v->ph[5] += f * 3.0f;  if (v->ph[5] >= 1.0f) v->ph[5] -= 1.0f;
    }
}

/* ---- picture ---------------------------------------------------------------------------- */
#define NSEG 7
static const char *const LAB[8] = {"GEESE", "ROCKET", "CRYSTALS", "BUNNY", "MOON", "MAPS", "SUMMER", "ROCKS"};
static struct { f32 vx, vy, S, tilt, jx, jy, t; } P;     /* the camera: vanishing point, scale, lean, shake, time */
static f32 camt, cam, vxo, vxv, hop, hopv, kick, kickv, shake, bxo, flash;
static f32 run_p, run_t, up_t;
static int run_n;
static uint32_t seen, run_seen;

static uint32_t hh(uint32_t a, uint32_t b)
{
    uint32_t h = a * 374761393u + b * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static SMALL void pj(f32 X, f32 Y, f32 z, f32 *sx, f32 *sy)
{
    f32 q = P.S / maxf(z, 0.3f);
    *sx = P.vx + X * q + P.jx;
    *sy = P.vy + Y * q + P.jy;
    *sy += (*sx - P.vx) * P.tilt;
}

/* a junction: the wall on one side is open on this segment (side +-1), 0 for none */
static SMALL int jct(int idx, int style)
{
    uint32_t h = hh((uint32_t)idx, 77u);
    return h % (style == 6 ? 3u : 7u) ? 0 : ((h >> 9) & 1u ? 1 : -1);
}

/* one box of the wall: edges, a faint face, a strip of tape, now and then a label */
static APART void box(int side, uint32_t id, int row, f32 za, f32 zb, f32 fa, f32 lw, f32 jit)
{
    f32 s = (f32)side, y0 = -0.8f + 0.45f * (f32)row, y1 = y0 + 0.45f, ym, ax, ay, bx, by, cx, cy, dx, dy, d = 0.0f;
    uint32_t h = hh(id, (uint32_t)row + 5u);
    if (jit > 0.0f && (h & 8u))                  /* a box that tumbles: it drops and leans out of line */
        d = jit * 0.22f * sin_turns(P.t * 0.45f + (f32)(h & 255u) * 0.004f);
    y0 += d;
    y1 += d;
    ym = (y0 + y1) * 0.5f;
    pj(s, y0, za, &ax, &ay);
    pj(s, y0, zb, &bx, &by);
    pj(s, y1, zb, &cx, &cy);
    pj(s, y1, za, &dx, &dy);
    if ((h & 3u) == 0u) {
        f32 q[8];
        q[0] = ax; q[1] = ay; q[2] = bx; q[3] = by; q[4] = cx; q[5] = cy; q[6] = dx; q[7] = dy;
        g_fill(q, 4, fa * 0.14f);
    }
    g_line(ax, ay, bx, by, lw, fa);
    g_line(ax, ay, dx, dy, lw, fa);
    if (row == 2)
        g_line(dx, dy, cx, cy, lw, fa * 0.8f);
    if ((h >> 4 & 3u) == 1u) {                   /* a strip of tape across the middle */
        f32 q[8], ta, tb, tc, td, te, tf, tg, th;
        pj(s, ym - 0.05f, za, &ta, &tb);
        pj(s, ym - 0.05f, zb, &tc, &td);
        pj(s, ym + 0.05f, zb, &te, &tf);
        pj(s, ym + 0.05f, za, &tg, &th);
        q[0] = ta; q[1] = tb; q[2] = tc; q[3] = td; q[4] = te; q[5] = tf; q[6] = tg; q[7] = th;
        g_fill(q, 4, fa * 0.4f);
    }
    if ((h >> 8) % 3u == 0u) {                   /* a label, as big as the box lets it be */
        f32 zc = (za + zb) * 0.5f, sz = 0.16f * P.S / zc, ext = absf(bx - ax), tw, lx, ly;
        const char *t = LAB[h >> 12 & 7u];
        if (sz < 5.0f)
            return;
        tw = g_text_w(t, sz);
        if (tw > ext * 0.9f)
            sz *= ext * 0.9f / tw;
        if (sz < 4.5f)
            return;
        lx = (ax + bx) * 0.5f;
        ly = (ay + by + cy + dy) * 0.25f;
        g_rect(lx - g_text_w(t, sz) * 0.5f - 2.0f, ly - sz * 0.8f, g_text_w(t, sz) + 4.0f, sz * 1.6f, fa * 0.3f);
        g_text(lx, ly - sz * 0.5f, t, sz, maxf(0.9f, sz * 0.12f), fa, 1);
    }
}

/* the far edge of an opening: the side corridor going off */
static APART void gap(int side, f32 za, f32 zb, f32 fa, f32 lw, f32 sun)
{
    f32 s = (f32)side, x0, y0, x1, y1, x2, y2, x3, y3;
    pj(s, -0.8f, zb, &x0, &y0);
    pj(s * 2.8f, -0.8f, zb, &x1, &y1);
    pj(s * 2.8f, 0.55f, zb, &x2, &y2);
    pj(s, 0.55f, zb, &x3, &y3);
    g_line(x0, y0, x1, y1, lw, fa * 0.7f);
    g_line(x1, y1, x2, y2, lw, fa * 0.7f);
    g_line(x2, y2, x3, y3, lw, fa * 0.7f);
    pj(s * 2.0f, -0.1f, (za + zb) * 0.5f, &x0, &y0);
    g_mode(G_ADD);
    g_glow(x0, y0, 0.9f * P.S / maxf((za + zb) * 0.5f, 0.5f), fa * (0.15f + 0.3f * sun));
    g_mode(G_MAX);
}

static APART void bunny_pic(const Vis *vis, f32 ink, f32 twi)
{
    f32 bx, by, u, z = 2.6f, ear = 0.0f;
    int pass;
    pj(0.0f, 0.55f, z, &bx, &by);
    u = 0.024f * P.S / z;
    bx += bxo + twi * shake * 3.0f * sin_turns(shake * 3.0f);
    ear = clampf(hopv * 0.0025f, -0.4f, 0.4f);
    g_ellipse(bx, by + 2.0f, 10.0f * u, 2.6f * u, 0.0f, 0.25f * ink);        /* its shadow on the floor */
    by += hop - 9.0f * u;                       /* (hop < 0: up) */
    for (pass = 0; pass < 2; pass++) {           /* a black halo first, then the silhouette */
        f32 grow = pass ? 0.0f : 2.0f, a = pass ? ink : 0.0f;
        g_mode(pass ? G_MAX : G_PAINT);
        g_ellipse(bx, by, 8.0f * u + grow, 7.0f * u + grow, 0.0f, a);
        g_disc(bx, by - 9.0f * u, 5.0f * u + grow, a);
        g_disc(bx, by + 6.0f * u, 2.8f * u + grow, pass ? ink * 0.7f : 0.0f);
        g_line(bx - 2.6f * u, by - 13.0f * u, bx - (2.6f + 4.0f * ear) * u, by - 24.0f * u, 3.4f * u + grow, a);
        g_line(bx + 2.6f * u, by - 13.0f * u, bx + (2.6f - 4.0f * ear) * u, by - 24.0f * u, 3.4f * u + grow, a);
    }
    g_mode(G_MAX);
    (void)vis;
}

static SMALL void bunny_draw(const Vis *vis)
{
    f32 dt = vis->dt, t = vis->t, bre = vis->k[0], bite = vis->k[1], twi = vis->k[2], sun = vis->k[3], mt = vis->algo_t;
    f32 lvl = vis->level, sa = 1.0f, f, fogk, lw, tgt = 0.0f, ink, glow_r, glow_a;
    int style = mt < 0.5f ? vis->algo_prev : vis->algo, i, base, k, side;

    if (vis->fresh) {
        seen = vis->notes;
        run_seen = vis->hand;
        run_n = 0;
        hop = hopv = kick = kickv = shake = up_t = flash = 0.0f;
    }
    if (vis->notes != seen) {                    /* a note: the bunny hops, the camera lurches */
        seen = vis->notes;
        hopv = -(200.0f + 180.0f * sat(vis->v[0].vel * (1.0f / 127.0f)));
        kickv += 2.5f;
        camt += 0.5f;                            /* the maze jumps one step per note */
        shake = 1.0f;
        bxo = clampf((vis->last_pitch - 60.0f) * 0.9f, -16.0f, 16.0f);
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
            hopv = -620.0f;
            eng_cue(CUE_PIP);
        }
    }
    run_t += dt;
    spring_z(&hop, &hopv, 0.0f, 15.0f, 0.4f, dt);
    spring_z(&kick, &kickv, 0.0f, 18.0f, 0.3f, dt);
    shake -= shake * minf(1.0f, dt * 6.0f);
    flash = maxf(0.0f, flash - dt * 1.5f);
    camt += dt * ((0.05f + 0.15f * lvl) * (style == 6 ? 0.7f : 1.0f));
    cam = (f32)ifloor(camt * 4.0f) * 0.25f;      /* the maze steps, it does not glide: still frames cost nothing */
    f = fractf(cam);
    base = ifloor(cam);

    for (i = 0; i < NSEG - 1; i++) {             /* the next opening ahead pulls the view round to it */
        side = jct(base + i, style);
        if (side) {
            tgt = (f32)side * 36.0f * sat(1.0f - ((f32)i - f) / 5.0f);
            break;
        }
    }
    spring_z(&vxo, &vxv, tgt, 3.0f, 0.8f, dt);
    P.t = (f32)ifloor(t * 0.5f) * 2.0f;
    P.S = 110.0f;
    P.vx = 120.0f + (f32)ifloor(vxo * 0.125f) * 8.0f + (style == 1 ? (f32)ifloor(5.0f * sin_turns(t * 0.25f)) * 2.0f : 0.0f);
    P.vy = 108.0f + (style == 1 ? (f32)ifloor(2.5f * sin_turns(t * 0.5f)) * 2.0f : 0.0f);
    P.jx = P.jy = 0.0f;                          /* the maze stays still; the bunny takes the shake */
    P.tilt = style == 3 ? (f32)ifloor(1.4f * sin_turns(t * 0.15f)) * 0.05f : 0.0f;
    fogk = 0.25f + 0.7f * bre + (style == 6 ? 0.3f : 0.0f) - (style == 7 ? 0.12f : 0.0f);
    lw = 0.8f + 1.0f * bite;
    ink = sa;

    g_mode(G_MAX);
    for (i = NSEG - 1; i >= 0; i--) {            /* far to near */
        f32 za = 1.0f + (f32)i - f, zb = za + 1.0f, fa = sa * sat(1.15f / (1.0f + fogk * ((za + zb) * 0.5f - 0.5f)));
        int idx = base + i, jd = jct(idx, style);
        f32 ax, ay, bx, by, wob = style == 5 ? (f32)ifloor(1.8f * sin_turns(t * 0.5f + za * 0.3f)) / 60.0f : 0.0f;
        pj(-1.0f, 0.55f + wob, za, &ax, &ay);
        pj(1.0f, 0.55f + wob, za, &bx, &by);
        g_line(ax, ay, bx, by, lw * 0.8f, fa * 0.5f);
        pj(0.0f, 0.55f, za + 0.25f, &ax, &ay);
        pj(0.0f, 0.55f, za + 0.65f, &bx, &by);
        g_line(ax, ay, bx, by, lw * 1.2f, fa * 0.7f);
        for (side = -1; side <= 1; side += 2) {
            if (jd == side) {
                gap(side, za, zb, fa, lw, sun);
                continue;
            }
            for (k = 0; k < 3; k++)
                box(side, (uint32_t)idx * 2u + (side > 0 ? 1u : 0u), k, za, zb, fa, lw,
                    style == 4 ? 0.3f + 0.7f * twi : 0.0f);
        }
    }

    g_mode(G_ADD);                               /* the flashlight, and the light at the end */
    g_beam(120.0f, 244.0f, P.vx, P.vy, 8.0f, 60.0f + 70.0f * sun, 0.12f + 0.2f * sun, 0.05f, 1.0f);
    glow_r = (style == 7 ? 70.0f : (style == 5 ? 55.0f : 20.0f)) * (0.6f + 0.8f * sun);
    glow_a = (style == 7 ? 0.85f : (style == 5 ? 0.55f : 0.22f * (0.4f + sun))) * sa;
    g_glow(P.vx, P.vy, glow_r + 60.0f * flash, glow_a + flash);
    if (style == 7)                              /* a sunny way out: shafts of it */
        for (i = 0; i < 6; i++) {
            f32 an = 0.5f + 0.1f * (f32)i;
            g_beam(P.vx, P.vy, P.vx + 190.0f * cos_turns(an), P.vy + 190.0f * sin_turns(an), 2.0f, 16.0f, 0.4f * sun, 0.0f, 1.0f);
        }
    if (bre > 0.02f)                             /* mist */
        g_glow(P.vx, P.vy + 40.0f, 90.0f, 0.3f * bre * sa);
    g_mode(G_MAX);

    bunny_pic(vis, ink, twi);

    if (up_t > 0.0f) {                           /* one up */
        f32 u = 1.0f - up_t;
        up_t -= dt * 0.45f;
        g_text(206.0f, 44.0f - 34.0f * ease_out(u), "1UP", 15.0f, 2.6f, sat(up_t * 4.0f), 1);
    }
}

const InstDef inst_bunny = {
    "BUNNY",
    {160, 230, 120},
    {"BREATH", "BITE", "TWITCH", "SUN"},
    {"WHISTLE", "RIDER", "BASS", "SLAP", "TWITCH", "CARIB", "MAZE", "SUMMER"},
    {{50, 50, 30, 50}, 0, {0, 40, 80, 30}, {0, 55, 0, 0}, {22, 3, 12, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    bunny_block, bunny_note, bunny_render, 0, bunny_draw,
};
