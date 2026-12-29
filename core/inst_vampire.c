/* VAMPIRE: inspired by "Vampire in the Corner" (Magdalena Bay, Imaginal Disk). No video found: an interpretation
 * within the album's visual language. Eerie and seductive: detuned, chorus-y organ and harpsichord plucks, a
 * breathy dark pad, a slow vibrato. The picture is the dark corner of a flat, theatrical bedroom set: two
 * walls, a moon window on a purple sky, a mirror that shows nothing, and a caped shape in the corner whose
 * eyes open on every note while bats flutter out.
 *
 *   K1 DARK   the filter closes (the walls dim)           K2 FANG  drive and bite (fangs, a harder glare)
 *   K3 CAPE   detune and vibrato depth (a wider cape)     K4 MIST  breath of noise (mist along the floor)
 *
 * VAMPIRE chorus saws, CORNER harpsichord, ORGAN drawbars, CAPE breathy pad, BITE FM stab, NIGHT sub pad,
 * MIRROR two pulses that cancel and return, BATS a squeaking dive.
 * (hidden) hold a tritone, bare: lightning, thunder, and the eyes in the dark open wide.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[NALGO] = {0.89f, 1.21f, 1.0f, 0.68f, 1.38f, 0.72f, 0.8f, 2.2f, 0.0f};
static const f32 PRATE[NALGO] = {0.0f, 3.5f, 0.0f, 0.0f, 2.5f, 0.0f, 0.0f, 6.0f, 0.0f};
static const f32 PFLOOR[NALGO] = {1.0f, 0.05f, 1.0f, 1.0f, 0.4f, 1.0f, 1.0f, 0.0f, 1.0f};

static void vampire_block(const Blk *b) { (void)b; }

static void vampire_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0x7A3C0DEu + v->idx * 6151u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 14; i++)
            v->s[i] = 0.0f;
        v->ph[0] = 0.0f;
        v->ph[1] = v->r1;
        v->ph[2] = v->r2;
    }
}

static void vampire_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i;
    f32 dk = b->k[0], fg = b->k[1], cp = b->k[2], ms = b->k[3], age = v->age;
    f32 pitch = v->pitch + b->bend, fe = 0.0f, q = 1.2f, idx = 0.0f, d, d1, d2, drive = 1.0f + fg * 3.5f;
    f32 a0, a1, da, pa = v->ph[0], pb = v->ph[1], pc = v->ph[2], mg = ms * 0.9f, nrm = LEVEL[algo];
    Svf fa, fb;

    pitch += (0.05f + 0.45f * cp) * tsin(age * 4.7f + v->r1) * sat(age * 2.0f);        /* the slow vibrato */
    switch (algo) {
    case 0: fe = 0.8f * (1.0f - exp2fx(-age * 1.2f)); break;                         /* VAMPIRE */
    case 1: fe = 2.4f * exp2fx(-age * 6.0f) - 0.5f; q = 1.8f; break;                 /* CORNER */
    case 2: fe = 1.0f; break;                                                        /* ORGAN */
    case 3: fe = 0.3f; mg += 0.35f; q = 0.9f; break;                                 /* CAPE */
    case 4: idx = (0.8f + 3.0f * fg) * VEL_FM(v) * exp2fx(-age * 5.0f) + 0.3f; fe = 1.2f; break;   /* BITE */
    case 5: pitch -= 12.0f; fe = 0.2f; q = 0.9f; break;                              /* NIGHT */
    case 6: fe = 0.9f; q = 1.5f; break;                                              /* MIRROR */
    default: pitch += 12.0f + 10.0f * exp2fx(-age * 12.0f); fe = 1.5f; break;        /* BATS */
    }
    d = minf(mtof(pitch) * b->isr, 0.3f);
    d1 = d * (1.0f + 0.003f + 0.012f * cp);
    d2 = d * (1.0f - 0.004f - 0.014f * cp);
    a0 = PFLOOR[algo] + (1.0f - PFLOOR[algo]) * exp2fx(-age * PRATE[algo]);
    a1 = PFLOOR[algo] + (1.0f - PFLOOR[algo]) * exp2fx(-(age + (f32)n * b->isr) * PRATE[algo]);
    da = (a1 - a0) / (f32)n;
    svf_set(&fa, 110.0f * exp2fx((1.0f - dk) * 6.3f + fe + (pitch - 60.0f) * (1.0f / 24.0f)), q, b->isr);
    svf_set(&fb, 260.0f * exp2fx((pitch - 48.0f) * (1.0f / 24.0f) + 1.0f), 3.0f, b->isr);

    for (i = 0; i < n; i++) {
        f32 x, lo, bp, lo2, bp2, nz = noise_s(&v->u[0]);
        switch (algo) {
        case 0: x = (saw_bl(pa, d) + saw_bl(pb, d1) + saw_bl(pc, d2)) * 0.33f; break;
        case 1: x = pulse_bl(pa, d, 0.3f) * 0.5f + pulse_bl(pb, d1, 0.45f) * 0.4f + 0.25f * tsin(pc * 2.0f); break;
        case 2: x = 0.25f * (tsin(pa) + 0.8f * tsin(2.0f * pa) + 0.5f * tsin(3.0f * pa) + 0.35f * tsin(4.0f * pa)
                             + tsin(pb) + 0.8f * tsin(2.0f * pb) + 0.5f * tsin(3.0f * pb)); break;
        case 3: x = saw_bl(pa, d) * 0.3f + tsin(pb) * 0.5f + tsin(pc) * 0.3f; break;
        case 4: x = 0.6f * tsin(pa + idx * tsin(pc)) + 0.4f * tsin(pb + idx * tsin(pc)); break;
        case 5: x = tsin(pa) * 0.6f + saw_bl(pb, d1) * 0.3f + tsin(pc) * 0.3f; break;
        case 6: x = (pulse_bl(pa, d, 0.5f) - pulse_bl(pb, d1, 0.5f)) * 0.5f; break;
        default: x = (tsin(pa + 0.6f * tsin(pc)) + tsin(pb)) * 0.5f * (0.7f + 0.3f * tsin(age * 38.0f)); break;
        }
        x = softclip(x * drive) * 0.8f;
        SVF_TICK(fa, &v->s[0], x, lo, bp);
        SVF_TICK(fb, &v->s[2], nz, lo2, bp2);
        out[i] = (lo + bp2 * mg) * nrm * (a0 + da * (f32)i);
        pa += d; if (pa >= 1.0f) pa -= 1.0f;
        pb += d1; if (pb >= 1.0f) pb -= 1.0f;
        pc += algo == 4 || algo == 7 ? d * 3.01f : d2; if (pc >= 1.0f) pc -= 1.0f;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pc;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define NBAT 6
static struct { f32 x, y, vx, vy, life, ph; } bat[NBAT];
static f32 eye, lev_v, tri_t, eyes_x, spawn;
static uint32_t sn[NVOICE], seen_n;
static int inited, eyes_done;

/* (hidden) a tritone held, bare: a flash, thunder, and the eyes in the dark open wide */
static APART void eyes_run(const Vis *vis)
{
    f32 u, open;
    int i, held = 0, n0 = 0, n1 = 0;
    for (i = 0; i < NVOICE; i++)
        if (vis->v[i].on && vis->v[i].gate && !vis->v[i].seq) {
            n1 = n0;
            n0 = vis->v[i].note;
            held++;
        }
    if (held == 2 && (n0 - n1 + 120) % 12 == 6)
        tri_t += vis->dt;
    else
        tri_t = 0.0f, eyes_done = 0;
    if (tri_t > 1.0f && !eyes_done && eyes_x <= 0.0f && EGGS_ON) {
        eyes_done = 1;
        eyes_x = 1.0f;
        eng_cue(CUE_HAUNT);
    }
    if (eyes_x <= 0.0f)
        return;
    eyes_x -= vis->dt * 0.24f;
    u = 1.0f - eyes_x;
    open = sat(u * 9.0f) * sat((1.0f - u) * 4.0f);
    if (u < 0.05f || (u > 0.09f && u < 0.11f))   /* the flash, and its second stroke */
        g_rect(0.0f, 0.0f, 240.0f, 240.0f, 0.55f);
    for (i = -1; i <= 1; i += 2) {
        f32 cx = 120.0f + 50.0f * (f32)i, cy = 34.0f;
        g_mode(G_PAINT);
        g_ellipse(cx, cy, 19.0f, 10.0f * open, 0.0f, 0.0f);
        g_mode(G_MAX);
        g_ellipse(cx, cy, 19.0f, 10.0f * open, 1.5f, 0.9f);
        g_line(cx, cy - 8.0f * open, cx, cy + 8.0f * open, 4.0f, 1.0f);
    }
}

static APART void bat_go(int i, f32 x, f32 y, uint32_t *r)
{
    bat[i].x = x; bat[i].y = y;
    bat[i].vx = (rng_f(r) < 0.5f ? -1.0f : 1.0f) * (30.0f + 50.0f * rng_f(r));
    bat[i].vy = -(20.0f + 60.0f * rng_f(r));
    bat[i].life = 1.0f; bat[i].ph = rng_f(r);
}

static APART void bat_draw(int i, f32 t, f32 a)
{
    f32 x = bat[i].x, y = bat[i].y, fl = 5.0f * sin_turns(t * 2.6f + bat[i].ph);
    g_disc(x, y, 1.8f, a);
    g_line(x, y, x - 7.0f, y - fl, 1.1f, a);
    g_line(x - 7.0f, y - fl, x - 11.0f, y - fl + 3.0f, 1.1f, a);
    g_line(x, y, x + 7.0f, y - fl, 1.1f, a);
    g_line(x + 7.0f, y - fl, x + 11.0f, y - fl + 3.0f, 1.1f, a);
}

/* the battery: the moon in the window, full to a sliver to new; on USB light travels round it */
static APART void moon_batt(const Vis *vis, f32 w)
{
    const f32 cx = 77.0f, cy = 79.0f, r = 9.5f;
    f32 f, k;
    int i;
    f = (f32)ifloor(vis->batt * 16.0f + 0.5f) * (1.0f / 16.0f);
    k = 0.25f * (f32)ifloor(4.0f * batt_blink(vis) + 0.5f);
    g_ring(cx, cy, r, 1.0f, 0.55f * w * k);                      /* the dark of the moon */
    for (i = 0; f > 0.0f && i < 19; i++) {                      /* row by row, from the terminator to the limb */
        f32 dy = (f32)(i - 9), d2 = r * r - dy * dy, x = d2 * rsqrtf(d2);
        g_rect(cx + x * (1.0f - 2.0f * f), cy + dy, 2.0f * f * x, 1.0f, 0.95f * k);
    }
    if (vis->batt_usb) {
        f32 a = (f32)ifloor(fractf(vis->t * 0.5f) * 24.0f) * (1.0f / 24.0f);
        g_arc(cx, cy, r + 4.0f, a, a + 0.3f, 1.8f, 0.95f);
    }
}

static APART void set_draw(int algo, f32 dk, f32 t, f32 lev, const Vis *vis)
{
    f32 w = 1.0f - 0.55f * dk, q[10];
    int i;
    q[0] = 0.0f; q[1] = 186.0f; q[2] = 150.0f; q[3] = 172.0f; q[4] = 240.0f; q[5] = 188.0f; q[6] = 240.0f; q[7] = 240.0f; q[8] = 0.0f; q[9] = 240.0f;
    g_rect(0.0f, 0.0f, 150.0f, 180.0f, 0.1f * w);                    /* the walls: flat, one in shadow */
    g_rect(150.0f, 0.0f, 90.0f, 180.0f, 0.2f * w);
    g_fill(q, 5, 0.14f * w);
    g_line(0.0f, 186.0f, 150.0f, 172.0f, 1.4f, 0.4f * w);
    g_line(150.0f, 172.0f, 240.0f, 188.0f, 1.4f, 0.4f * w);
    g_line(150.0f, 0.0f, 150.0f, 172.0f, 1.2f, 0.3f * w);
    /* the moon window on its purple sky */
    g_rect(44.0f, 62.0f, 44.0f, 70.0f, 0.34f * w);
    g_ellipse(66.0f, 62.0f, 22.0f, 18.0f, 0.0f, 0.34f * w);
    if (vis->batt >= 0.0f)
        moon_batt(vis, w);
    else
        g_disc(algo == 5 ? 60.0f : 72.0f, 78.0f, algo == 5 ? 6.0f : 11.0f, 0.95f);
    if (algo == 5 && vis->batt < 0.0f) {
        g_mode(G_PAINT);
        g_disc(64.0f, 76.0f, 6.0f, 0.0f);
        g_mode(G_MAX);
        g_disc(60.0f, 78.0f, 6.0f, 0.0f);
    }
    for (i = 0; i < (algo == 5 ? 12 : 3); i++) {
        f32 s = 0.4f + 0.5f * sin_turns(t * 0.3f + (f32)i * 0.37f);
        g_disc(48.0f + 36.0f * (f32)((i * 7) % 5) * 0.25f, 66.0f + (f32)((i * 11) % 6) * 10.0f, 0.9f, s * w);
    }
    g_line(66.0f, 44.0f, 66.0f, 132.0f, 1.6f, 0.7f * w);
    g_line(44.0f, 96.0f, 88.0f, 96.0f, 1.6f, 0.7f * w);
    g_line(44.0f, 62.0f, 44.0f, 134.0f, 2.2f, 0.7f * w);
    g_line(88.0f, 62.0f, 88.0f, 134.0f, 2.2f, 0.7f * w);
    g_arc(66.0f, 62.0f, 22.0f, 0.5f, 1.0f, 2.2f, 0.7f * w);
    g_line(40.0f, 134.0f, 92.0f, 134.0f, 2.6f, 0.7f * w);
    /* the mirror, which shows nothing; a glint crosses it */
    {
        f32 mx = algo == 6 ? 200.0f : 205.0f, rx = algo == 6 ? 28.0f : 20.0f, ry = algo == 6 ? 48.0f : 34.0f, g = fractf(t * (algo == 6 ? 0.35f : 0.12f));
        g_ellipse(mx, 108.0f, rx, ry, 0.0f, 0.03f);
        g_ellipse(mx, 108.0f, rx, ry, 2.4f, 0.65f * w);
        if (g < 0.5f) g_line(mx - rx * 0.6f + g * rx * 2.4f, 108.0f - ry * 0.5f, mx - rx * 0.9f + g * rx * 2.4f, 108.0f + ry * 0.2f, 1.4f, 0.6f * sin_turns(g));
    }
    switch (algo) {
    case 1:                                                          /* a candle on the floor */
        g_rect(50.0f, 196.0f, 5.0f, 14.0f, 0.55f * w);
        g_ellipse(52.5f, 191.0f, 2.2f, 4.5f + 1.5f * sin_turns(t * 3.1f), 0.0f, 0.9f);
        g_glow(52.5f, 191.0f, 18.0f + 4.0f * lev, 0.4f);
        break;
    case 2:                                                          /* organ pipes against the wall */
        for (i = 0; i < 5; i++) {
            f32 h = 14.0f + 6.0f * (f32)((i * 3) % 5);
            g_rect(168.0f + 12.0f * (f32)i, 170.0f - h, 8.0f, h, (0.25f + 0.5f * lev) * w);
        }
        break;
    default: break;
    }
}

static SMALL void vampire_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i;
    f32 dt = vis->dt, t = vis->t, dk = vis->k[0], fg = vis->k[1], cp = vis->k[2], ms = vis->k[3];
    f32 fade = 0.3f + 0.7f * absf(2.0f * vis->algo_t - 1.0f), lev, e, sp = 1.0f + 0.7f * cp, p[16];
    uint32_t *r = vis->rng;

    if (vis->fresh || !inited) {
        inited = 1;
        for (i = 0; i < NBAT; i++) bat[i].life = 0.0f;
        seen_n = vis->notes;
        eye = lev_v = tri_t = eyes_x = 0.0f;
        eyes_done = 0;
    }
    lev_v += (vis->level - lev_v) * minf(1.0f, dt * 6.0f);
    lev = sat(lev_v * 3.0f);
    eye = maxf(0.0f, eye - dt * 1.2f);
    for (i = 0; i < NVOICE; i++) {
        if (vis->v[i].serial != sn[i]) {
            int j, free_b = -1;
            sn[i] = vis->v[i].serial;
            eye = 1.0f;
            for (j = 0; j < NBAT; j++) if (bat[j].life <= 0.0f) { free_b = j; break; }
            if (free_b >= 0) bat_go(free_b, 150.0f, 80.0f, r);
        }
    }
    if (algo == 7) {                                                 /* BATS: the window keeps letting them out */
        spawn += dt;
        if (spawn > 0.5f) {
            spawn = 0.0f;
            for (i = 0; i < NBAT; i++) if (bat[i].life <= 0.0f) { bat_go(i, 66.0f, 90.0f, r); break; }
        }
    }

    set_draw(algo, dk, t, lev, vis);

    /* mist along the floor */
    for (i = 0; i < (ms > 0.05f ? 2 : 0); i++)
        g_glow(60.0f + 120.0f * (f32)i + 16.0f * sin_turns(t * 0.03f + (f32)i * 0.33f), 208.0f, 32.0f, 0.3f * ms * fade);

    /* the caped shape in the corner: erased out of the set, with a thin rim of moonlight */
    g_mode(G_PAINT);
    g_disc(150.0f, 64.0f, 11.0f, 0.0f);
    p[0] = 133.0f; p[1] = 56.0f; p[2] = 143.0f; p[3] = 78.0f; p[4] = 139.0f; p[5] = 94.0f;
    g_fill(p, 3, 0.0f);
    p[0] = 167.0f; p[1] = 56.0f; p[2] = 157.0f; p[3] = 78.0f; p[4] = 161.0f; p[5] = 94.0f;
    g_fill(p, 3, 0.0f);
    p[0] = 138.0f; p[1] = 76.0f; p[2] = 162.0f; p[3] = 76.0f;
    p[4] = 150.0f + 26.0f * sp + 3.0f * sin_turns(t * 0.2f); p[5] = 176.0f;
    p[6] = 150.0f - 26.0f * sp - 3.0f * sin_turns(t * 0.2f + 0.3f); p[7] = 176.0f;
    g_fill(p, 4, 0.0f);
    g_mode(G_MAX);
    g_line(139.0f, 80.0f, 150.0f - 26.0f * sp, 175.0f, 1.1f, 0.4f * fade);
    g_arc(150.0f, 64.0f, 11.0f, 0.55f, 0.85f, 1.1f, 0.4f * fade);

    /* the eyes */
    e = sat(0.2f + 0.8f * eye + 0.6f * lev + 0.4f * fg) * fade;
    if (algo == 4 || fg > 0.6f) {                                    /* fangs */
        f32 fa = sat(0.3f + eye) * fade;
        p[0] = 146.0f; p[1] = 71.0f; p[2] = 148.5f; p[3] = 71.0f; p[4] = 147.0f; p[5] = 71.0f + 3.0f + 5.0f * fg;
        g_fill(p, 3, fa);
        p[0] = 151.5f; p[2] = 154.0f; p[4] = 153.0f;
        g_fill(p, 3, fa);
    }
    for (i = -1; i <= 1; i += 2) {
        f32 ex = 150.0f + 6.0f * (f32)i;
        g_ellipse(ex, 63.0f, 2.6f, (0.3f + 1.5f * e) * (fractf(t * 0.2f) > 0.97f ? 0.2f : 1.0f), 0.0f, e);
    }
    g_glow(150.0f, 63.0f, 13.0f, 0.45f * e);

    /* the bats */
    for (i = 0; i < NBAT; i++) {
        if (bat[i].life <= 0.0f) continue;
        bat[i].x += bat[i].vx * dt + 8.0f * dt * sin_turns(t * 1.7f + bat[i].ph);
        bat[i].y += bat[i].vy * dt + 14.0f * dt * sin_turns(t * 1.1f + bat[i].ph * 3.0f);
        bat[i].life -= dt * 0.35f;
        if (bat[i].x < -12.0f || bat[i].x > 252.0f || bat[i].y < -10.0f) bat[i].life = 0.0f;
        bat_draw(i, t, sat(bat[i].life * 3.0f) * fade);
    }
    g_mode(G_MAX);
    eyes_run(vis);
}

const InstDef inst_vampire = {
    "NOCTURNE",
    {170, 120, 255},
    {"DARK", "FANG", "CAPE", "MIST"},
    {"FANG", "SHADOW", "ORGAN", "CAPE", "BITE", "NIGHT", "MIRROR", "BATS"},
    {{35, 30, 20, 30}, 0, {20, 60, 80, 50}, {5, 12, 22, 2}, {34, 6, 78, 42}, {0, 3, 1, 60}, {0, 0, 0}},
    0.225f,
    vampire_block, vampire_note, vampire_render, 0, vampire_draw,
};
