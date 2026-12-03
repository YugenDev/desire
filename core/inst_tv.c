/* TV: inspired by "Watching T.V." (Magdalena Bay, Imaginal Disk). The video starts in a gentle children's-TV world
 * of round green hills and a big sun, then turns psychedelic when the blue birds burst into flames. The sound
 * is a warm, wobbly VHS synth (tape wow and flutter, soft square and vibraphone, a cosy pad) that catches fire
 * with the fuzz. The picture is a boxy CRT on a hill with a tiny picture in it, little birds, and a sky that
 * goes acid when they ignite.
 *
 *   K1 WOBBLE  tape wow and flutter depth             the hills sway, the birds fly more wildly
 *   K2 WARM    the low-pass opens                     the sun grows
 *   K3 FUZZ    drive, burning distortion              the birds catch fire, the sky turns
 *   K4 TAPE    hiss and flutter rate                  static on the screen
 *
 * TV soft square, VHS vibraphone, CHANNEL a cosy pad, STATIC a tone in a noise band, BIRDS chirps, FLAMES a
 * burning fuzz lead, SUNNY music-box bells, LATE a dark detuned drone.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[NALGO] = {0.9f, 0.9f, 0.75f, 0.75f, 0.85f, 0.45f, 0.9f, 0.7f, 0.0f};
static const f32 DRV[8] = {0.6f, 0.5f, 0.5f, 0.6f, 0.5f, 3.0f, 0.4f, 0.9f};   /* drive with the fuzz at 0 */
static const f32 CUT[8] = {5.5f, 6.0f, 5.0f, 6.0f, 6.5f, 6.5f, 7.0f, 4.0f};     /* the warm filter's base, octaves over 20 Hz... */

static void tv_block(const Blk *b) { (void)b; }

static void tv_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0x7A3E5A17u + v->idx * 2801u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 6; i++)
            v->s[i] = 0.0f;
        v->ph[0] = 0.0f;
        v->ph[1] = v->r1;
        v->ph[2] = v->r2;
        v->ph[3] = 0.0f;
    }
}

static void tv_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i;
    f32 wb = b->k[0], wm = b->k[1], fz = b->k[2], tp = b->k[3], age = v->age, vl = (f32)v->vel * (1.0f / 127.0f);
    f32 pitch = v->pitch + b->bend, d, d1, d2, drv, hiss = tp * 0.12f, nrm = LEVEL[algo];
    f32 pa = v->ph[0], pb = v->ph[1], pc = v->ph[2], pd = v->ph[3];
    f32 wow = (0.05f + 0.5f * wb) * (tsin(age * 0.8f + v->r1) + 0.5f * tsin(age * (5.0f + 9.0f * tp) + v->r2));
    f32 c, am = 1.0f, fe = 0.0f;
    Svf fa, fb;

    if (algo == 4) {                             /* a chirp, over and over */
        c = fractf(age * (3.0f + 3.0f * wb));
        pitch += 14.0f * c * (1.0f - c);
    }
    if (algo == 6) am = 0.35f + 0.65f * exp2fx(-age * 2.2f);
    if (algo == 1) am = 0.3f + 0.7f * exp2fx(-age * 1.1f);
    if (algo == 2) fe = 1.0f - exp2fx(-age * 1.6f);
    pitch += wow;
    d = minf(mtof(pitch) * b->isr, 0.3f);
    d1 = d * 1.006f;
    d2 = d * 0.9935f;
    drv = (DRV[algo] + fz * 6.0f) * (0.45f + 0.7f * vl);
    svf_set(&fa, 20.0f * exp2fx(CUT[algo] + wm * 3.5f + fe + (pitch - 60.0f) * (1.0f / 36.0f) + 0.5f * vl), 0.9f, b->isr);
    svf_set(&fb, 700.0f * exp2fx(wm * 2.0f + 0.7f * tsin(age * 0.6f + v->r1)), 3.0f, b->isr);

    for (i = 0; i < n; i++) {
        f32 x, lo, bp, nz = noise_s(&v->u[0]), y;
        switch (algo) {
        case 0: x = pulse_bl(pa, d, 0.5f) * 0.5f + tsin(pb) * 0.5f; break;
        case 1: x = (tsin(pa) + 0.45f * tsin(pb) * exp2fx(-age * 5.0f)) * am * (1.0f + 0.3f * tsin(pc * 0.5f)); break;
        case 2: x = (saw_bl(pa, d) + saw_bl(pb, d1) + saw_bl(pc, d2)) * 0.4f; break;
        case 3: x = tsin(pa) * 0.7f; break;
        case 4: x = tsin(pa) + 0.3f * tsin(pa * 2.0f + 0.1f); break;
        case 5: x = saw_bl(pa, d) * 0.6f + pulse_bl(pb, d1, 0.35f) * 0.5f; break;
        case 6: x = (tsin(pa) + 0.4f * tsin(pb) + 0.2f * tsin(pc)) * am; break;
        default: x = pulse_bl(pa, d * 0.5f, 0.3f) * 0.5f + saw_bl(pb, d1) * 0.3f + tsin(pd) * 0.4f; break;
        }
        x = softclip(x * drv) * (0.9f + 0.1f / (drv + 0.5f));
        SVF_TICK(fa, &v->s[0], x, lo, bp);
        y = lo;
        if (algo == 3) {                         /* the tone sits in a band of snow */
            f32 lo2, bp2;
            SVF_TICK(fb, &v->s[2], nz, lo2, bp2);
            y += bp2 * (0.5f + 0.9f * tp);
        }
        out[i] = (y + nz * hiss) * nrm;
        pa += d; if (pa >= 1.0f) pa -= 1.0f;
        pb += algo == 0 ? d * 0.5f : algo == 1 ? d * 4.0f : algo == 6 ? d * 3.0f : d1; if (pb >= 1.0f) pb -= 1.0f;
        pc += algo == 6 ? d * 5.0f : algo == 1 ? 6.0f * b->isr : d2; if (pc >= 1.0f) pc -= 1.0f;
        pd += d * 0.5f * 1.004f; if (pd >= 1.0f) pd -= 1.0f;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pc; v->ph[3] = pd;
}

/* ---- picture ---------------------------------------------------------------------------- */
static f32 fire, lev_s;
static uint32_t seen_n;

static APART void flame(f32 x, f32 y, f32 s, f32 jit, f32 a)
{
    f32 p[6];
    p[0] = x - s; p[1] = y; p[2] = x + s; p[3] = y; p[4] = x + jit; p[5] = y - 3.0f * s;
    g_fill(p, 3, a);
    g_disc(x, y, s, a);
    p[0] = x - 0.5f * s; p[2] = x + 0.5f * s; p[4] = x + jit * 0.6f; p[5] = y - 1.8f * s;
    g_fill(p, 3, 1.0f);
}

/* a hill: the top half of an ellipse, as two convex fills */
static APART void hill(f32 cx, f32 cy, f32 rx, f32 ry, f32 a)
{
    f32 p[16];
    int i, h;
    for (h = 0; h < 2; h++) {
        for (i = 0; i < 6; i++) {
            f32 u = 0.5f + 0.24f * (f32)h + (f32)i * 0.052f;
            p[i * 2] = clampf(cx + rx * cos_turns(u), -4.0f, 244.0f);
            p[i * 2 + 1] = cy + ry * sin_turns(u);
        }
        p[12] = p[10]; p[13] = 244.0f; p[14] = p[0]; p[15] = 244.0f;
        g_fill(p, 8, a);
    }
}

static APART void bird(f32 x, f32 y, f32 t, f32 on, f32 jit, f32 a)
{
    f32 fl = 4.5f * sin_turns(t);
    f32 p[6];
    if (on > 0.0f) flame(x, y, 3.0f + 4.0f * on, jit, 0.55f + 0.45f * on);
    p[0] = x - 6.0f; p[1] = y - fl; p[2] = x; p[3] = y; p[4] = x + 6.0f; p[5] = y - fl;
    g_poly(p, 3, 0, 1.4f, a);
    g_disc(x, y, 2.0f, a);
}

static SMALL void tv_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, nb, ns;
    f32 dt = vis->dt, t = vis->t, wb = vis->k[0], wm = vis->k[1], fz = vis->k[2], tp = vis->k[3];
    f32 lev, sx = 170.0f, sy = 64.0f, sr = 24.0f + 12.0f * wm, base, sw, scr;
    uint32_t *r = vis->rng;
    char ch[2];

    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = sat(lev_s * 2.0f);
    if (vis->fresh) { fire = 0.0f; seen_n = vis->notes; }
    if (vis->notes != seen_n) { seen_n = vis->notes; fire = minf(1.2f, fire + 0.2f + 0.5f * fz); }
    base = algo == 5 ? 0.9f : algo == 3 || algo == 7 ? 0.2f : 0.0f;
    fire = maxf(base * 0.5f + 0.0f, fire - dt * 0.5f);
    scr = sat(fire + fz * 0.4f + base);
    if (algo == 7) { sr = 9.0f; sx = 190.0f; sy = 40.0f; }
    sw = 3.0f * wb * sin_turns(t * 0.2f);

    /* sky: the sun (a moon, late), rays and acid rings when it turns */
    g_disc(sx, sy, sr, algo == 7 ? 0.6f : 0.9f);
    g_ring(sx, sy, sr + 4.0f, 1.3f, 0.5f);
    if (algo == 6)
        for (i = 0; i < 10; i++) {
            f32 a = (f32)i * 0.1f + t * 0.02f;
            g_line(sx + (sr + 8.0f) * cos_turns(a), sy + (sr + 8.0f) * sin_turns(a), sx + (sr + 18.0f) * cos_turns(a), sy + (sr + 18.0f) * sin_turns(a), 1.4f, 0.6f);
        }
    if (algo == 7)
        for (i = 0; i < 9; i++)
            g_disc(14.0f + (f32)i * 27.0f, 16.0f + 24.0f * fractf((f32)i * 0.618f), 1.0f + (f32)(i & 1), 0.45f + 0.3f * sin_turns(t * 0.3f + (f32)i));
    if (scr > 0.05f) {
        for (i = 0; i < 2; i++) {
            f32 p = fractf(t * 0.25f + (f32)i * 0.5f);
            g_ring(sx, sy, sr + 6.0f + p * 70.0f, 1.6f, 0.5f * scr * (1.0f - p));
        }
    }

    /* the hills: round, green, flat */
    hill(200.0f - sw, 225.0f, 120.0f, 80.0f, 0.3f);
    hill(100.0f, 215.0f, 170.0f, 62.0f, 0.5f);

    /* the TV on the hill: antenna, a boxy body, the small picture, knobs and feet */
    g_line(100.0f, 110.0f, 88.0f, 90.0f, 1.3f, 0.7f);
    g_line(100.0f, 110.0f, 114.0f, 92.0f, 1.3f, 0.7f);
    g_rect(68.0f, 108.0f, 64.0f, 46.0f, 0.75f);
    g_mode(G_PAINT);
    g_rect(73.0f, 113.0f, 40.0f, 36.0f, 0.05f);
    g_mode(G_MAX);
    g_rect(118.0f, 114.0f, 9.0f, 8.0f, 0.3f);
    g_disc(122.5f, 130.0f, 2.6f, 0.2f);
    g_disc(122.5f, 140.0f, 2.6f, 0.2f);
    g_line(76.0f, 154.0f, 74.0f, 159.0f, 1.8f, 0.7f);
    g_line(124.0f, 154.0f, 126.0f, 159.0f, 1.8f, 0.7f);
    g_disc(81.0f, 124.0f, 5.0f + 5.0f * lev + 4.0f * scr, 0.4f + 0.5f * scr);
    g_ellipse(93.0f, 146.0f, 20.0f, 6.0f, 0.0f, 0.3f);
    if (scr > 0.2f)
        for (i = 0; i < 3; i++)
            g_ring(93.0f, 131.0f, 4.0f + 14.0f * fractf(t * 0.5f + (f32)i * 0.33f), 1.4f, 0.8f * scr);
    if (algo == 1) {
        f32 y = 113.0f + 36.0f * fractf(t * 0.4f);
        g_line(73.0f, y, 113.0f, y, 1.8f, 0.5f);
    }
    if (algo == 2) {
        ch[0] = (char)('1' + (int)((vis->last_pitch > 0.0f ? vis->last_pitch : 0.0f)) % 9);
        ch[1] = 0;
        g_text(93.0f, 118.0f, ch, 14.0f, 2.0f, 0.9f, 1);
    }
    ns = algo == 3 ? 14 + (int)(tp * 18.0f) : (int)(tp * 12.0f);
    for (i = 0; i < ns; i++)
        g_disc(75.0f + 36.0f * rng_f(r), 115.0f + 32.0f * rng_f(r), 1.0f, 0.8f);

    /* the birds, and the flames they burst into */
    nb = algo == 4 ? 8 : 4;
    for (i = 0; i < nb; i++) {
        f32 ph = fractf(t * (0.025f + 0.01f * (f32)(i & 3)) * (1.0f + wb) + (f32)i * (1.0f / (f32)nb));
        f32 on = sat(scr * 1.4f - (f32)i * 0.08f);
        bird(-10.0f + ph * 260.0f, 38.0f + 10.0f * (f32)(i & 3) + 14.0f * wb * sin_turns(t * 0.3f + (f32)i * 0.37f), t * (2.5f + 1.5f * wb) + (f32)i * 0.3f,
             on, 3.0f * rng_s(r), 0.9f);
    }
}

const InstDef inst_tv = {
    "TV",
    {120, 255, 140},
    {"WOBBLE", "WARM", "FUZZ", "TAPE"},
    {"TV", "VHS", "CHANNEL", "STATIC", "BIRDS", "FLAMES", "SUNNY", "LATE"},
    {{35, 30, 50, 10}, 0, {12, 50, 85, 40}, {0, 55, 0, 0}, {22, 4, 30, 55}, {0, 3, 1, 60}, {0, 0, 0}},
    0.28f,
    tv_block, tv_note, tv_render, 0, tv_draw,
};
