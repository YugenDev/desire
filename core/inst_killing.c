/* KILLING: inspired by "Killing Time" (Magdalena Bay, Imaginal Disk). No video found: an interpretation. Restless
 * synth-pop that watches the clock: muted, clock-like plucks, a tick on every beat with a slight swing, and a
 * glassy arpeggio that steps on the same ticks. The picture is a waiting room out of time: wall clocks whose
 * hands spin, a pendulum, an hourglass, and a pair of bouncing polygons trailing across the wall like a
 * Windows 95 screensaver. Every note jolts the hands and sends the polygons off faster.
 *
 *   K1 TICK    the clock click on every beat (0: none), how bright      how fast the hands run
 *   K2 SWING   how late the off-beat tick falls                         how far the pendulum throws
 *   K3 GLASS   the glass arpeggio, its bell index                       sand in the hourglass, a second polygon
 *   K4 DECAY   how long the pluck and the glass ring                    how long the polygons' trails are
 *
 * KILLING a clavinet pulse, TICK a dry click of a pulse, TOCK a low mallet, WAIT a slow saw pad, LOOP a
 * saw that re-plucks twice a beat, ALARM a two-tone beeper, SAND a grain of noise, MIDNITE a deep bell.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct KA {
    f32 off, dec, fc, tk, gl, rt, lv;
    uint8_t wave, pat;
} KA;
static const KA KT[8] = {
    /* KILLING */ {0.0f, 0.9f, 500.0f, 0.5f, 0.6f, 1.0f, 0.35f, 0, 0},
    /* TICK    */ {0.0f, 0.18f, 900.0f, 0.9f, 0.4f, 1.0f, 0.79f, 1, 1},
    /* TOCK    */ {-12.0f, 1.4f, 400.0f, 0.6f, 0.35f, 0.5f, 0.39f, 2, 2},
    /* WAIT    */ {0.0f, 2.5f, 350.0f, 0.3f, 0.7f, 0.5f, 0.65f, 3, 3},
    /* LOOP    */ {0.0f, 0.5f, 600.0f, 0.4f, 0.6f, 2.0f, 1.12f, 4, 0},
    /* ALARM   */ {0.0f, 0.5f, 1200.0f, 0.4f, 0.2f, 2.0f, 0.7f, 5, 3},
    /* SAND    */ {0.0f, 0.5f, 2500.0f, 0.9f, 0.5f, 1.0f, 1.65f, 6, 1},
    /* MIDNITE */ {-12.0f, 3.0f, 500.0f, 0.5f, 0.5f, 0.5f, 0.42f, 7, 2},   /* lv: leveled to within 2.5 dB on a C4 at velocity 100 */
};
static const int8_t ARP[4][4] = {{0, 7, 12, 16}, {0, 12, 7, 19}, {0, 3, 7, 10}, {0, 5, 12, 17}};

static void killing_block(const Blk *b) { (void)b; }

static void killing_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0x71C4D00Du + v->idx * 2713u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 14; i++) v->s[i] = 0.0f;
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        v->s[3] = 1.0f;                          /* the first tick falls on the note */
        v->s[4] = -1.0f;
        v->s[6] = 1.0f;
    }
}

static void killing_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const KA *a = &KT[b->algo < 8 ? b->algo : 0];
    f32 tkn = b->k[0], sw = 0.5f + 0.28f * b->k[1], gl = b->k[2], dk = b->k[3];
    f32 pitch = v->pitch + b->bend, dec = a->dec * exp2fx((dk - 0.5f) * 3.0f), isr = b->isr;
    f32 pe = exp2fx(-v->age * 1.4427f / dec), pe1 = exp2fx(-(v->age + (f32)n * isr) * 1.4427f / dec), dpe = (pe1 - pe) / (f32)n;
    f32 du = a->rt * b->bpm * (1.0f / 60.0f) * isr, u = v->s[3], step = v->s[4];
    f32 tk = v->s[2], ge = v->s[5], g = v->s[6], lpn = v->s[7], d = v->s[8], dg = v->s[9];
    f32 ga = v->s[10], gm = v->s[11], ka = onepole_k(0.001f, b->sr);     /* the glass and the re-pluck, ramped in over a millisecond: no step at every beat */
    f32 pa = v->ph[0], pb = v->ph[1], pg = v->ph[2], pm = v->ph[3], pt = v->ph[4], pe0 = pe;
    f32 tkl = a->tk * tkn * 1.1f, gla = a->gl * (0.15f + 0.85f * gl), gi = 0.3f + 2.2f * gl;
    f32 tkd = 1.0f - onepole_k(0.012f, b->sr), gek = 1.0f - onepole_k(0.25f * exp2fx((dk - 0.5f) * 1.5f), b->sr);
    f32 gk = 1.0f - onepole_k(maxf(0.03f, dec * 0.2f), b->sr), tf = a->wave == 2 ? 900.0f * isr : 1800.0f * isr;
    int i, w = a->wave;
    Svf f;

    svf_set(&f, a->fc * exp2fx(tkn * 2.5f + 1.5f * pe0 + (pitch - 60.0f) * (1.0f / 24.0f)), 1.5f, isr);
    for (i = 0; i < n; i++) {
        f32 nz = noise_s(&v->u[0]), x, lo, bp, ck, gs, hp;
        int trig = 0;
        u += du;
        if (u >= 1.0f) { u -= 1.0f; trig = 1; }
        else if (u >= sw && u - du < sw) trig = 1;
        if (trig) {
            int si;
            tk = 1.0f; ge = 1.0f; g = 1.0f; step += 1.0f;
            si = (int)step;
            dg = minf(mtof(pitch + 12.0f + (f32)ARP[a->pat][si & 3]) * isr, 0.45f);
            d = minf(mtof(pitch + a->off + (w == 5 && (si & 1) ? 5.0f : 0.0f)) * isr, 0.4f);
        }
        switch (w) {
        case 0: x = pulse_bl(pa, d, 0.28f) + 0.4f * tsin(pb); pb += d * 0.5f; break;
        case 1: x = pulse_bl(pa, d, 0.15f); break;
        case 2: x = tsin(pa) + 0.35f * tsin(pa * 2.0f); break;
        case 3: x = 0.5f * (saw_bl(pa, d) + saw_bl(pb, d * 1.006f)); pb += d * 1.006f; break;
        case 4: x = saw_bl(pa, d) * gm; g *= gk; break;
        case 5: x = pulse_bl(pa, d, 0.5f) * gm; g *= gk; break;
        case 6: x = nz * 0.8f; break;
        default: x = tsin(pa + (0.3f + 1.5f * pe) * tsin(pb)); pb += d * 3.5f; break;
        }
        ga += (ge - ga) * ka;
        gm += (g - gm) * ka;
        SVF_TICK(f, &v->s[0], x, lo, bp);
        lpn += 0.25f * (nz - lpn);
        hp = nz - lpn;
        ck = tk * (hp * 0.6f + 0.5f * tsin(pt)) * tkl;
        gs = tsin(pg + gi * ga * tsin(pm)) * ga * gla;
        out[i] = (lo * pe + ck + gs * 0.5f) * a->lv;
        tk *= tkd; ge *= gek; pe += dpe;
        pa += d; pa -= (f32)ifloor(pa);
        pb -= (f32)ifloor(pb);
        pg += dg; pg -= (f32)ifloor(pg);
        pm += dg * 3.5f; pm -= (f32)ifloor(pm);
        pt += tf; pt -= (f32)ifloor(pt);
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pg; v->ph[3] = pm; v->ph[4] = pt;
    if (tk < 1e-15f) tk = 0.0f;                  /* nothing left to drift into a denormal */
    if (ge < 1e-15f) ge = 0.0f;
    if (g < 1e-15f) g = 0.0f;
    v->s[2] = tk; v->s[3] = u; v->s[4] = step; v->s[5] = ge; v->s[6] = g; v->s[7] = lpn; v->s[8] = d; v->s[9] = dg;
    v->s[10] = ga; v->s[11] = gm;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define NT 8
static f32 poly[2][16], hist[NT][2][8], jo, jov, pop, popv, hand, acc, spa, sandp, lev_s;
static uint32_t seen;
static int hn, inited;

/* hands step in 1/48 turns, like a ticking clock, so they sit still between steps */
static f32 qh(f32 x) { return (f32)ifloor(x * 48.0f) * (1.0f / 48.0f); }

/* a wall clock: a ring, twelve marks, two hands (angles in turns, 0 = up) */
static APART void clock(f32 x, f32 y, f32 r, f32 m, f32 h, f32 a, f32 marks)
{
    int i;
    m = qh(m); h = qh(h);
    g_ring(x, y, r, 1.8f, a);
    for (i = 0; i < 12; i++) {
        f32 t = (f32)i * (1.0f / 12.0f), s = sin_turns(t), c = -cos_turns(t), l = (i % 3) ? 0.1f : 0.18f;
        g_line(x + s * r * (1.0f - l), y + c * r * (1.0f - l), x + s * r * 0.92f, y + c * r * 0.92f, 1.3f, a * marks);
    }
    g_line(x, y, x + sin_turns(h) * r * 0.5f, y - cos_turns(h) * r * 0.5f, 2.6f, a);
    g_line(x, y, x + sin_turns(m) * r * 0.8f, y - cos_turns(m) * r * 0.8f, 1.8f, a);
    g_disc(x, y, 2.2f, a);
}

/* an hourglass, fill = how much of the sand has run down (0..1) */
static APART void glass(f32 x, f32 y, f32 w, f32 h, f32 fill, f32 flow, f32 a)
{
    f32 s = 1.0f - fill, p[6];
    g_line(x - w - 3.0f, y - h, x + w + 3.0f, y - h, 2.0f, a);
    g_line(x - w - 3.0f, y + h, x + w + 3.0f, y + h, 2.0f, a);
    p[0] = x - w; p[1] = y - h; p[2] = x + w; p[3] = y - h; p[4] = x; p[5] = y;
    g_poly(p, 3, 1, 1.4f, a * 0.7f);
    p[1] = y + h; p[3] = y + h; p[5] = y;
    g_poly(p, 3, 1, 1.4f, a * 0.7f);
    p[0] = x - w * s; p[1] = y - h * s; p[2] = x + w * s; p[3] = y - h * s; p[4] = x; p[5] = y;
    if (s > 0.05f) g_fill(p, 3, a * 0.8f);
    p[0] = x - w * fill; p[1] = y + h; p[2] = x + w * fill; p[3] = y + h; p[4] = x; p[5] = y + h - h * fill * 0.9f;
    if (fill > 0.05f) g_fill(p, 3, a * 0.8f);
    if (s > 0.02f) g_line(x, y, x, y + h * (1.0f - fill * 0.9f), 1.0f, a * flow);
}

/* the polygons: four corners bouncing, the last positions kept as a trail */
static APART void mystify(int np, int nt, f32 sp, f32 a, uint32_t *r)
{
    int i, j, k;
    for (j = 0; j < np; j++)
        for (i = 0; i < 4; i++) {
            f32 *p = &poly[j][i * 4];
            if (p[2] == 0.0f) { p[0] = 20.0f + 200.0f * rng_f(r); p[1] = 20.0f + 200.0f * rng_f(r); p[2] = 24.0f + 22.0f * rng_s(r); p[3] = 20.0f + 22.0f * rng_s(r); }
        }
    for (k = 0; k < np; k++) {
        for (i = 0; i < 4; i++) {
            f32 *p = &poly[k][i * 4];
            p[0] += p[2] * sp; p[1] += p[3] * sp;
            if (p[0] < 6.0f || p[0] > 234.0f) { p[2] = -p[2]; p[0] = clampf(p[0], 6.0f, 234.0f); }
            if (p[1] < 6.0f || p[1] > 234.0f) { p[3] = -p[3]; p[1] = clampf(p[1], 6.0f, 234.0f); }
        }
    }
    for (j = 0; j < nt; j++) {
        f32 al = a * (1.0f - (f32)j / (f32)nt) * 0.8f;
        for (k = 0; k < np; k++) {
            f32 q[8];
            for (i = 0; i < 4; i++) {
                const f32 *s = j ? &hist[(hn - j + NT * 4) % NT][k][i * 2] : &poly[k][i * 4];
                q[i * 2] = s[0];
                q[i * 2 + 1] = s[1];
            }
            if (j) g_poly(q, 4, 1, 1.0f, al);
            else g_poly(q, 4, 1, 1.4f, a);
        }
    }
}

/* the battery: a sand timer of its own standing on the floor. The sand still up is the charge; on USB power it
 * runs back up, and on a low battery it blinks */
static APART void timer(const Vis *vis)
{
    const f32 x = 22.0f, y = 205.0f, w = 9.0f, h = 17.0f;
    f32 b = sat(vis->batt), k = batt_blink(vis), q[8], u;
    int i;
    if (vis->batt < 0.0f) return;
    g_mode(G_PAINT); g_rect(x - w - 5.0f, y - h - 3.0f, 2.0f * w + 10.0f, 2.0f * h + 6.0f, 0.0f); g_mode(G_MAX);
    for (i = -1; i <= 1; i += 2) {
        g_line(x - w - 3.0f, y + h * (f32)i, x + w + 3.0f, y + h * (f32)i, 2.4f, 0.75f);
        g_line(x + (w + 2.0f) * (f32)i, y - h, x + (w + 2.0f) * (f32)i, y + h, 1.0f, 0.3f);
        g_line(x - w, y + h * (f32)i, x, y, 1.0f, 0.45f);
        g_line(x + w, y + h * (f32)i, x, y, 1.0f, 0.45f);
    }
    u = 0.2f + 0.8f * b;                                  /* up: what is left (a little even when empty) */
    g_fill((const f32[]){x - w * u, y - h * u, x + w * u, y - h * u, x, y}, 3, k);
    u = 1.0f - b;                                         /* down: what has run */
    if (u > 0.05f) {
        q[0] = x - w; q[1] = y + h; q[2] = x + w; q[3] = y + h;
        q[4] = x + w * (1.0f - u); q[5] = y + h - h * u; q[6] = x - w * (1.0f - u); q[7] = q[5];
        g_fill(q, 4, 0.45f);
    }
    if (vis->batt_usb)
        for (i = 0; i < 3; i++) {                         /* grains climbing back through the neck */
            f32 p = fractf((f32)ifloor(vis->t * 8.0f) * 0.125f + (f32)i * (1.0f / 3.0f));
            g_disc(x + (f32)(i - 1) * 2.0f * absf(p - 0.5f), y + 12.0f - 24.0f * p, 1.6f, 1.0f);
        }
}

static SMALL void killing_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, nt, np;
    f32 dt = vis->dt, t = vis->t, tkn = vis->k[0], swg = vis->k[1], gl = vis->k[2], dk = vis->k[3];
    f32 fade = 0.3f + 0.35f * (f32)(int)(2.0f * absf(2.0f * vis->algo_t - 1.0f) + 0.5f), lev, m, hr, cx = 120.0f, cy = 96.0f, cr = 50.0f, fill;
    f32 pend, bx, by, sp, ang, tq;
    uint32_t *r = vis->rng;
    static const f32 HS[8] = {0.12f, 0.25f, 0.06f, 0.03f, 0.2f, 0.15f, 0.05f, 0.0f};

    if (vis->fresh || !inited) {
        inited = 1;
        seen = vis->notes;
        for (i = 0; i < 16; i++) poly[0][i] = poly[1][i] = 0.0f;
    }
    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = sat(lev_s * 2.0f);
    if (vis->notes != seen) { seen = vis->notes; jov += 1.6f; popv += 2.0f; }
    spring_z(&jo, &jov, 0.0f, 14.0f, 0.25f, dt);
    spring_z(&pop, &popv, 0.0f, 14.0f, 0.3f, dt);
    hand += dt * HS[algo] * (0.4f + 2.5f * tkn);
    sandp += dt * (1.0f / 9.0f) * (0.4f + 1.6f * gl);
    sandp -= (f32)ifloor(sandp);
    fill = sandp;
    m = qh(hand + jo);
    hr = qh(hand * (1.0f / 12.0f) + 0.25f * jo);
    if (algo == 1) m = (f32)ifloor(m * 60.0f) * (1.0f / 60.0f);
    if (algo == 7) { m = jo; hr = 0.25f * jo; }

    /* the wall and the floor: still */
    g_line(0.0f, 226.0f, 240.0f, 226.0f, 1.4f, 0.3f * fade);

    /* the screensaver polygons: pixels of motion only, drawn behind the rest */
    nt = 2 + (int)(dk * 2.99f);
    np = algo == 4 ? 2 : (gl > 0.5f ? 2 : 1);
    acc += dt;
    spa += dt * (0.8f + 1.4f * pop + 0.6f * lev);
    sp = 0.0f;
    if (acc > 0.15f) {                           /* the polygons step, so they sit still between steps */
        int k;
        acc = 0.0f;
        hn = (hn + 1) % NT;
        for (k = 0; k < 2; k++)
            for (i = 0; i < 4; i++) { hist[hn][k][i * 2] = poly[k][i * 4]; hist[hn][k][i * 2 + 1] = poly[k][i * 4 + 1]; }
        sp = spa;
        spa = 0.0f;
    }
    mystify(np, nt, sp, 0.4f * fade, r);

    /* the clocks, the pendulum, the hourglass */
    switch (algo) {
    case 1: cy = 100.0f; cr = 58.0f; break;
    case 3: cy = 38.0f; cr = 22.0f; break;
    case 6: cx = 172.0f; cy = 72.0f; cr = 28.0f; break;
    default: break;
    }
    if (algo == 2) {                             /* TOCK: the clock melts over the edge of the shelf */
        g_ellipse(cx, cy + 10.0f, cr, cr * 0.78f, 1.8f, 0.9f * fade);
        g_ellipse(cx + 20.0f, cy + 62.0f, 9.0f, 18.0f, 1.6f, 0.7f * fade);
        g_line(cx, cy + 10.0f, cx + sin_turns(hr) * 24.0f, cy + 10.0f - cos_turns(hr) * 18.0f, 2.6f, fade);
        g_line(cx, cy + 10.0f, cx + sin_turns(m) * 38.0f, cy + 10.0f - cos_turns(m) * 28.0f, 1.8f, fade);
        g_disc(cx, cy + 10.0f, 2.2f, fade);
    } else if (algo == 4) {                      /* LOOP: clocks inside clocks, each running at its own pace */
        for (i = 0; i < 3; i++)
            clock(cx, cy, cr - 16.0f * (f32)i, hand * (1.0f + 1.7f * (f32)i) + jo, hand * (0.4f + 0.6f * (f32)i), fade * (1.0f - 0.2f * (f32)i), i == 0 ? 1.0f : 0.0f);
    } else {
        clock(cx, cy, cr, m, hr, fade, algo == 7 ? 1.0f : 0.8f);
        if (algo == 5) {                         /* ALARM: the bells on top shake as it rings */
            f32 sh = (lev + pop) * 2.5f * sin_turns(t * 14.0f);
            g_disc(cx - cr * 0.7f + sh, cy - cr * 0.85f, 7.0f, fade);
            g_disc(cx + cr * 0.7f + sh, cy - cr * 0.85f, 7.0f, fade);
            g_line(cx - cr * 0.7f, cy - cr * 0.72f, cx - cr * 0.55f, cy - cr * 0.55f, 1.5f, fade);
            g_line(cx + cr * 0.7f, cy - cr * 0.72f, cx + cr * 0.55f, cy - cr * 0.55f, 1.5f, fade);
            for (i = 0; i < 2; i++)
                g_arc(cx, cy, cr + 8.0f + 10.0f * (f32)i + 6.0f * pop, 0.1f, 0.4f, 1.2f, (0.2f + 0.4f * lev) * fade * (1.0f - 0.4f * (f32)i));
        }
        if (algo == 7) {
            g_arc(200.0f, 44.0f, 14.0f, 0.55f, 1.05f, 3.0f, 0.8f * fade);
            for (i = 0; i < 5; i++) g_disc(30.0f + 45.0f * (f32)i, 20.0f + 16.0f * sin_turns((f32)i * 0.37f), 1.2f, 0.7f * fade);
        }
    }
    if (algo == 0 || algo == 1 || algo == 3 || algo == 5) {                /* small clocks on the wall */
        f32 ys = algo == 3 ? 150.0f : 52.0f;
        if (algo != 1) clock(algo == 3 ? 52.0f : 36.0f, ys, algo == 3 ? 20.0f : 18.0f, hand * 5.0f + jo, hand * 0.4f, 0.8f * fade, 0.0f);
        if (algo == 0 || algo == 3) clock(algo == 3 ? 190.0f : 206.0f, algo == 3 ? 150.0f : 48.0f, 14.0f, -hand * 3.0f + jo, -hand * 0.25f, 0.8f * fade, 0.0f);
    }
    if (algo != 5 && algo != 3 && algo != 4) {                             /* the pendulum */
        tq = (f32)ifloor(t * 12.0f) * (1.0f / 12.0f);
        pend = (0.09f + 0.08f * swg) * sin_turns(tq * 0.55f) + (0.05f * swg) * sin_turns(tq * 1.1f);
        ang = pend + 0.01f * lev;
        bx = cx + sin_turns(ang) * 70.0f; by = 152.0f + cos_turns(ang) * 70.0f - 0.0f * pend;
        if (algo == 6) { bx = 56.0f + sin_turns(ang) * 24.0f; by = 190.0f; }
        else {
            g_line(cx, 152.0f, bx, by, 1.4f, 0.8f * fade);
            g_disc(bx, by, 7.0f, fade);
        }
    }
    if (algo == 0 || algo == 2 || algo == 5)
        glass(algo == 5 ? 200.0f : 196.0f, 186.0f, 11.0f, 20.0f, fill, 0.4f + 0.5f * gl, fade);
    if (algo == 3) glass(cx, 128.0f, 30.0f, 50.0f, fill, 0.4f + 0.5f * gl, fade);
    if (algo == 6) {
        glass(80.0f, 130.0f, 28.0f, 48.0f, fill, 0.4f + 0.5f * gl, fade);
        for (i = 0; i < 4 + (int)(gl * 8.0f); i++) {                       /* grains thrown across by the notes */
            f32 p = fractf(t * 0.7f + (f32)i * 0.173f);
            g_disc(84.0f + p * 60.0f, 140.0f + 70.0f * p * p - 40.0f * p * (1.0f - p) * (1.0f + pop), 1.2f, 0.6f * fade);
        }
    }
    timer(vis);
}

const InstDef inst_killing = {
    "HOURGLASS",
    {255, 200, 80},
    {"TICK", "SWING", "GLASS", "DECAY"},
    {"IDLE", "TICK", "TOCK", "WAIT", "LOOP", "ALARM", "SAND", "MIDNITE"},
    {{50, 40, 50, 50}, 0, {0, 40, 60, 30}, {0, 55, 0, 0}, {18, 3, 20, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.36f,
    killing_block, killing_note, killing_render, 0, killing_draw,
};
