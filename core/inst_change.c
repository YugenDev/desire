/* CHANGE: inspired by Djo, "DECIDE" (2022). The album is '80s synthwave with lush pads, a chiptune / 8-bit arcade
 * streak, heavy Auto-Tune, a robot voice (vocoder) on "Climax", distorted synths and falsetto on "Change",
 * bellowing bass, a Blade Runner-like "Half Life" and a boss-battle intro on "Go for It". The cover is a
 * silhouetted figure holding out a Magic 8 Ball with its window facing out; neon, Tron-like. All synthesized.
 *
 *   K1 FUZZ   drive into the soft clipper             the halo's edge gets jagged
 *   K2 SNAP   auto-tune: a scoop onto the note, hard  the 8 ball's answer flips and snaps faster
 *   K3 GLOW   filter opening                          neon glow of halo and ball
 *   K4 CRUSH  sample-rate and bit crush               the halo loses sides (round to blocky)
 *
 * CHANGE two distorted saws with a falsetto sine above, CLIMAX a saw through two vowel formants (a vocoder
 * robot), HALFLIF a slow detuned saw pad that opens, GOFORIT a pulse arpeggio (boss intro), RUNNER 8-bit
 * pulse and triangle in few bits, GLOOM a saw, square and sub that bellow, ONANDON a four-saw pad, ENDBEGN a
 * breathy falsetto in one formant, hard-tuned. Picture: the figure and its 8 ball in a neon halo over a
 * grid floor; each note flips the answer. Each algorithm adds one thing: rays, vocoder bars, rain, a boss
 * bar, invaders, a floor shock, stars, an auto-tune staircase.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LV[8] = {0.55f, 0.9f, 0.5f, 0.6f, 0.6f, 0.7f, 0.5f, 0.85f};     /* level */
static const f32 DR[8] = {2.2f, 1.0f, 0.8f, 1.4f, 0.8f, 1.6f, 0.7f, 0.8f};       /* drive with the fuzz at 0 */
static const f32 CT[8] = {6.0f, 6.5f, 5.0f, 6.0f, 6.5f, 4.6f, 4.6f, 7.5f};       /* cutoff base, octaves over 20 Hz */
static const f32 ARP[4] = {0.0f, 3.0f, 7.0f, 12.0f};
static const f32 VOW[6] = {700.0f, 1220.0f, 400.0f, 1900.0f, 320.0f, 870.0f};    /* F1, F2 of a, e, o-ish */

static void change_block(const Blk *b) { (void)b; }

static void change_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0xDEC1DE01u + v->idx * 2663u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 8; i++)
            v->s[i] = 0.0f;
        for (i = 0; i < 4; i++)
            v->ph[i] = 0.0f;
        v->ph[1] = v->r1;
        v->ph[2] = v->r2;
        v->u[1] = 0u;
    }
}

static void change_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo & 7, i, hc = (int)v->u[1], hn;
    f32 fz = b->k[0], sn = b->k[1], gl = b->k[2], cr = b->k[3], age = v->age, vl = (f32)v->vel * (1.0f / 127.0f);
    f32 pitch = v->pitch + b->bend, d, drv, fc, q = 0.8f, lev, il, held = v->s[6], sc, f1 = 0.0f, f2 = 0.0f;
    f32 inc[4], p[4], lv = LV[algo];
    Svf fa, fb, fd;

    /* auto-tune: a scoop onto the note that gets harder with SNAP, a human wobble when it is off */
    sc = (v->r1 < 0.5f ? -1.0f : 1.0f) * (1.0f + 2.5f * v->r2) * sn * exp2fx(-age * (10.0f + 30.0f * sn));
    pitch += sc + 0.4f * (1.0f - sn) * sat(age * 2.0f) * tsin(age * 5.5f + v->r2);
    if (algo == 3) pitch += ARP[((int)(age * 13.0f)) & 3];
    if (algo == 2 || algo == 6) pitch += 0.12f * tsin(age * 0.35f + v->r1);
    d = minf(mtof(pitch) * b->isr, 0.3f);
    switch (algo) {
    case 0: inc[0] = d; inc[1] = d * 1.0058f; inc[2] = d * 2.0f; inc[3] = 0.0f; break;
    case 1: inc[0] = d; inc[1] = d * 1.003f; inc[2] = 0.0f; inc[3] = 0.0f; break;
    case 2: inc[0] = d * 0.9948f; inc[1] = d; inc[2] = d * 1.0064f; inc[3] = d * 0.5f; break;
    case 3: inc[0] = d; inc[1] = d * 0.5f; inc[2] = 0.0f; inc[3] = 0.0f; break;
    case 4: inc[0] = d; inc[1] = d * 0.5f; inc[2] = 0.0f; inc[3] = 0.0f; break;
    case 5: inc[0] = d; inc[1] = d * 0.5f; inc[2] = d * 0.5f; inc[3] = 0.0f; break;
    case 6: inc[0] = d * 0.9965f; inc[1] = d; inc[2] = d * 1.0045f; inc[3] = d * 1.0095f; break;
    default: inc[0] = d; inc[1] = d * 2.0f; inc[2] = d * 3.0f; inc[3] = 0.0f; break;
    }
    fc = 20.0f * exp2fx(CT[algo] + 3.0f * gl + 0.5f * vl + (pitch - 60.0f) * (1.0f / 36.0f));
    if (algo == 5) { fc *= 1.0f + 4.0f * exp2fx(-age * 5.0f); q = 1.6f; }
    if (algo == 2) fc *= 1.0f + 2.0f * sat(age * 0.4f);
    if (algo == 6) fc *= 1.0f + 1.5f * sat(age * 0.5f);
    svf_set(&fa, fc, q, b->isr);
    if (algo == 1 || algo == 7) {                /* two vowel formants; CLIMAX walks through three vowels */
        f32 u = algo == 1 ? age * 2.5f : 0.0f, fr = fractf(u), sh = 0.7f + 0.6f * gl;
        int i0 = ((int)u) % 3, i1 = (i0 + 1) % 3;
        f1 = lerpf(VOW[i0 * 2], VOW[i1 * 2], fr) * sh;
        f2 = lerpf(VOW[i0 * 2 + 1], VOW[i1 * 2 + 1], fr) * sh;
        svf_set(&fb, f1, 5.0f, b->isr);
        svf_set(&fd, f2, 5.0f, b->isr);
    }
    drv = (DR[algo] + fz * 7.0f) * (0.5f + 0.6f * vl);
    hn = 1 + (int)(cr * 10.0f);
    lev = exp2fx(8.0f - 5.5f * cr);
    if (algo == 4) lev = minf(lev, 24.0f);
    il = 1.0f / lev;
    p[0] = v->ph[0]; p[1] = v->ph[1]; p[2] = v->ph[2]; p[3] = v->ph[3];

    for (i = 0; i < n; i++) {
        f32 x, lo, bp, y, nz = noise_s(&v->u[0]);
        switch (algo) {
        case 0: x = (saw_bl(p[0], d) + saw_bl(p[1], inc[1])) * 0.45f + 0.3f * tsin(p[2]); break;
        case 1: x = saw_bl(p[0], d) * 0.6f + pulse_bl(p[1], inc[1], 0.3f) * 0.4f; break;
        case 2: x = (saw_bl(p[0], inc[0]) + saw_bl(p[1], d) + saw_bl(p[2], inc[2])) * 0.3f + tsin(p[3]) * 0.35f; break;
        case 3: x = pulse_bl(p[0], d, 0.25f) * 0.5f + pulse_bl(p[1], inc[1], 0.5f) * 0.35f; break;
        case 4: x = pulse_bl(p[0], d, (((int)(age * 9.0f)) & 1) ? 0.125f : 0.5f) * 0.55f + (4.0f * absf(p[1] - 0.5f) - 1.0f) * 0.45f; break;
        case 5: x = saw_bl(p[0], d) * 0.5f + pulse_bl(p[1], inc[1], 0.5f) * 0.4f + tsin(p[2]) * 0.5f; break;
        case 6: x = (saw_bl(p[0], inc[0]) + saw_bl(p[1], d) + saw_bl(p[2], inc[2]) + saw_bl(p[3], inc[3])) * 0.25f; break;
        default: x = tsin(p[0]) + 0.5f * tsin(p[1]) + 0.25f * tsin(p[2]) + nz * 0.05f; break;
        }
        SVF_TICK(fa, &v->s[0], x, lo, bp);
        y = lo;
        if (algo == 1 || algo == 7) {
            f32 l2, b2, l3, b3;
            SVF_TICK(fb, &v->s[2], x, l2, b2);
            SVF_TICK(fd, &v->s[4], x, l3, b3);
            y = algo == 1 ? 0.2f * lo + (b2 + 0.7f * b3) * fb.k * 2.0f : 0.5f * lo + (b2 + 0.5f * b3) * fb.k * 1.5f;
        }
        y = softclip(y * drv) * (0.9f + 0.1f / (drv + 0.5f));
        if (hc <= 0) { hc = hn; held = (f32)ifloor(y * lev + 0.5f) * il; }
        hc--;
        out[i] = held * lv;
        p[0] += inc[0]; if (p[0] >= 1.0f) p[0] -= 1.0f;
        p[1] += inc[1]; if (p[1] >= 1.0f) p[1] -= 1.0f;
        p[2] += inc[2]; if (p[2] >= 1.0f) p[2] -= 1.0f;
        p[3] += inc[3]; if (p[3] >= 1.0f) p[3] -= 1.0f;
    }
    v->ph[0] = p[0]; v->ph[1] = p[1]; v->ph[2] = p[2]; v->ph[3] = p[3];
    v->s[6] = held;
    v->u[1] = (uint32_t)hc;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define HY 146.0f                                /* the horizon */
#define HX 112.0f                                /* the halo's centre */
#define HYC 104.0f
#define BX 172.0f                                /* the 8 ball */
#define BY 108.0f
static f32 jag[24], pc[10], pop, popv, fa_, fv_, ft_, ray, lev_s;
static int inited, hits;
static uint32_t seen_n;

/* the neon halo behind the figure: n sides, edge pushed by FUZZ */
static APART void halo(int n, f32 fz, f32 gl, f32 a)
{
    f32 pts[48], r;
    int i;
    for (i = 0; i < n; i++) {
        r = 48.0f * (1.0f + 0.25f * fz * (jag[i] - 0.5f) * 2.0f);
        pts[i * 2] = HX + r * cos_turns((f32)i / (f32)n);
        pts[i * 2 + 1] = HYC + r * sin_turns((f32)i / (f32)n);
    }
    g_disc(HX, HYC, 46.0f, (0.3f + 0.3f * gl) * a);
    g_poly(pts, n, 1, 1.5f, (0.75f + 0.25f * gl) * a);
    g_ellipse(HX, HYC, 41.0f, 41.0f, 1.2f, (0.2f + 0.25f * gl) * a);
}

/* a perspective floor: lines go to the vanishing point on the horizon, the rest slide towards us in steps */
static APART void grid(f32 t, f32 a)
{
    int i;
    f32 off = (f32)(int)(t * 3.0f) * (1.0f / 24.0f);
    g_line(0.0f, HY, 240.0f, HY, 1.4f, 0.8f * a);
    for (i = -4; i <= 4; i++)
        g_line(HX + (f32)i * 6.0f, HY, HX + (f32)i * 50.0f, 244.0f, 1.1f, 0.4f * a);
    for (i = 0; i < 6; i++) {
        f32 p = fractf(off + (f32)i * (1.0f / 6.0f));
        g_line(0.0f, HY + 98.0f * p * p, 240.0f, HY + 98.0f * p * p, 1.1f, (0.2f + 0.45f * p) * a);
    }
}

/* the silhouette, cut out of whatever is behind it, and the ball it holds out */
static APART void figure(f32 gl, f32 a)
{
    static const f32 coat[] = {86, 200, 94, 118, 104, 104, 116, 104, 126, 118, 134, 200};
    int i;
    f32 by = BY + pop * 2.0f;
    g_mode(G_PAINT);
    g_disc(110.0f, 90.0f, 9.5f, 0.0f);
    g_fill(coat, 6, 0.0f);
    g_line(122.0f, 118.0f, 154.0f, 110.0f, 6.0f, 0.0f);
    g_mode(G_MAX);
    g_glow(BX, by, 30.0f, (0.2f + 0.3f * gl + 0.3f * sat(ray)) * a);
    g_disc(BX, by, 16.0f, 0.14f * a);
    g_ring(BX, by, 16.0f, 1.6f, 0.9f * a);
    g_disc(BX - 7.0f, by - 8.0f, 2.0f, 0.6f * a);
    g_ring(BX, by, 7.5f, 1.3f, 0.9f * a);
    {
        f32 tr[6];
        for (i = 0; i < 3; i++) {
            tr[i * 2] = BX + 5.0f * cos_turns(fa_ + 0.25f + (f32)i * (1.0f / 3.0f));
            tr[i * 2 + 1] = by + 5.0f * sin_turns(fa_ + 0.25f + (f32)i * (1.0f / 3.0f));
        }
        g_fill(tr, 3, 0.85f * a);
    }
    g_line(122.0f, 118.0f, 154.0f, 110.0f, 1.0f, 0.0f);
}

static SMALL void change_draw(const Vis *vis)
{
    int algo = (vis->algo_t < 0.5f ? vis->algo_prev : vis->algo) & 7, i, n;
    f32 dt = vis->dt, t = vis->t, fz = vis->k[0], sn = vis->k[1], gl = vis->k[2], cr = vis->k[3];
    f32 a = 0.3f + 0.7f * absf(2.0f * vis->algo_t - 1.0f), lev;
    uint32_t *rg = vis->rng;

    if (vis->fresh || !inited) {
        inited = 1; seen_n = vis->notes; hits = 0; ray = 0.0f; fa_ = fv_ = ft_ = 0.0f;
        for (i = 0; i < 24; i++) jag[i] = rng_f(rg);
        for (i = 0; i < 10; i++) pc[i] = 0.5f;
    }
    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = sat(lev_s * 2.0f);
    if (vis->notes != seen_n) {
        seen_n = vis->notes; popv += 1.6f; ray = 1.0f; ft_ += 0.5f; hits++;
        for (i = 0; i < 24; i++) jag[i] = rng_f(rg);
        for (i = 9; i > 0; i--) pc[i] = pc[i - 1];
        pc[0] = fractf(vis->last_pitch * (1.0f / 12.0f));
    }
    spring_z(&pop, &popv, 0.0f, 18.0f, 0.3f, dt);
    spring_z(&fa_, &fv_, ft_, 6.0f + 16.0f * sn, 0.35f, dt);
    ray = maxf(0.0f, ray - dt * 1.2f);
    n = iclamp(24 - (int)(cr * 19.0f), 5, 24);

    halo(n, fz, gl, 1.0f);
    grid(t, 1.0f);
    figure(gl, 1.0f);
    switch (algo) {
    case 0:                                      /* rays burst out of the halo on a note */
        if (ray > 0.02f)
            for (i = 0; i < 8; i++) {
                f32 an = (f32)i * 0.125f + 0.0625f, r0 = 54.0f, r1 = 54.0f + 16.0f * ray;
                g_line(HX + r0 * cos_turns(an), HYC + r0 * sin_turns(an), HX + r1 * cos_turns(an), HYC + r1 * sin_turns(an), 1.3f, 0.7f * ray * a);
            }
        break;
    case 1:                                      /* vocoder bars */
        for (i = 0; i < 8; i++) {
            f32 h = (f32)((int)(4.0f + 26.0f * lev * sat(0.5f + 0.5f * tsin(t * 3.0f + (f32)i * 0.19f))) & ~3);
            g_rect(168.0f + 8.0f * (f32)i, 236.0f - h, 6.0f, h, 0.7f * a);
        }
        break;
    case 2:                                      /* rain */
        for (i = 0; i < 14; i++) {
            f32 p = fractf(t * 0.9f + (f32)i * 0.37f), x = fractf((f32)i * 0.618034f) * 240.0f;
            g_line(x, p * 244.0f - 6.0f, x - 3.0f, p * 244.0f + 4.0f, 1.0f, 0.3f * a);
        }
        break;
    case 3:                                      /* a boss bar that loses a segment a note */
        g_poly((const f32[]){40.0f, 12.0f, 200.0f, 12.0f, 200.0f, 24.0f, 40.0f, 24.0f}, 4, 1, 1.3f, 0.6f * a);
        for (i = 0; i < 12 - hits % 13; i++) g_rect(43.0f + 13.0f * (f32)i, 15.0f, 11.0f, 6.0f, 0.8f * a);
        break;
    case 4: {                                    /* invaders marching in two steps */
        int sp2 = ((int)(t * 2.0f)) & 1;
        for (i = 0; i < 5; i++) {
            f32 x = 50.0f + 28.0f * (f32)i + 6.0f * (f32)sp2;
            g_rect(x, 16.0f, 12.0f, 6.0f, 0.75f * a);
            g_rect(x + 2.0f, 12.0f, 8.0f, 4.0f, 0.75f * a);
            g_rect(x + (sp2 ? 0.0f : 2.0f), 22.0f, 3.0f, 4.0f, 0.75f * a);
            g_rect(x + (sp2 ? 9.0f : 7.0f), 22.0f, 3.0f, 4.0f, 0.75f * a);
        }
        break;
    }
    case 5:                                      /* the bass shocks the floor */
        if (ray > 0.02f) {
            f32 rr = 20.0f + (1.0f - ray) * 110.0f;
            g_ellipse(HX, 196.0f, rr, rr * 0.25f, 1.5f, 0.8f * ray * a);
        }
        break;
    case 6:                                      /* stars */
        for (i = 0; i < 10; i++) {
            f32 x = fractf((f32)i * 0.7548777f + 0.1f) * 230.0f + 5.0f, y = 8.0f + fractf((f32)i * 0.5698403f) * 40.0f;
            g_disc(x, y, 1.0f + (f32)(((int)(t * 2.0f) + i) & 3) * 0.4f, 0.8f * a);
        }
        break;
    default:                                     /* the auto-tune staircase: every note snaps to a line */
        for (i = 0; i < 5; i++) g_line(20.0f, 14.0f + 8.0f * (f32)i, 220.0f, 14.0f + 8.0f * (f32)i, 1.0f, 0.2f * a);
        {
            f32 pts[40];
            for (i = 0; i < 10; i++) {
                f32 y = 14.0f + 8.0f * (f32)(int)(pc[9 - i] * 4.99f);
                pts[i * 4] = 20.0f + 20.0f * (f32)i;
                pts[i * 4 + 1] = y;
                pts[i * 4 + 2] = 40.0f + 20.0f * (f32)i;
                pts[i * 4 + 3] = y;
            }
            g_poly(pts, 20, 0, 1.6f, 0.85f * a);
        }
        break;
    }
}

const InstDef inst_change = {
    "CHANGE",
    {40, 225, 255},
    {"FUZZ", "SNAP", "GLOW", "CRUSH"},
    {"CHANGE", "CLIMAX", "HALFLIF", "GOFORIT", "RUNNER", "GLOOM", "ONANDON", "ENDBEGN"},
    {{50, 50, 20, 15}, 0, {0, 50, 100, 80}, {0, 55, 0, 0}, {0, 3, 18, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    change_block, change_note, change_render, 0, change_draw,
};
