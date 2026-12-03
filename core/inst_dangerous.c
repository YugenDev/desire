/* DANGEROUS: inspired by Michael Jackson, "Dangerous" (1991). Teddy Riley's new jack swing (swung programmed
 * drums, synth and brass stabs), samples of car horns, chains and breaking glass standing in for drums, finger
 * snaps and beatbox, a heavy metal guitar and a sequenced high-speed guitar ("Black or White"), gospel
 * ("Will You Be There", "Keep the Faith"), industrial percussion ("Jam"). The cover was painted by Mark Ryden:
 * here only a generic gold masquerade mask in a circus/fairground frame of marquee bulbs; "Remember the Time"
 * is gold and sand, pyramids.
 *
 *   K1 PUNCH  the hit: FM clang, horn blast, stab bite, kick, pick, organ click, choir spread, gate bite
 *   K2 GRIT   drive and bite (the vowel in THERE, the horn's filter in WILD)
 *   K3 SWING  inharmonicity, chain rattle, stab delay, snap delay, dive, riff speed, leslie, vibrato, gate swing
 *   K4 SHINE  ring time, glass, stab length, whisper, cab presence, riff ring, upper drawbars, air, clang
 *
 * JAM struck metal, WILD horn + chain + glass, TRIP swung synth/brass stabs, CLOSET snaps and a beatbox kick
 * over a whisper, BLACK a metal power chord with a whammy dive, WHITE a sequenced high-speed riff, FAITH a
 * gospel organ, THERE a choir, DANGER (the ninth) a gated, distorted supersaw with industrial clangs.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[NALGO] = {0.63f, 0.49f, 0.88f, 1.52f, 0.49f, 0.54f, 0.52f, 0.46f, 0.66f};
static const int8_t RIFF[8] = {0, 12, 7, 12, 0, 12, 10, 12};
static const f32 VOW[4][2] = {{300.0f, 870.0f}, {730.0f, 1090.0f}, {270.0f, 2290.0f}, {270.0f, 2290.0f}};   /* OO AA EE */
#define GATE_PAT 0xB6B5u

static void d_block(const Blk *b) { (void)b; }

static void d_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0x0DA46E40u + v->idx * 3571u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 14; i++) v->s[i] = 0.0f;
        for (i = 0; i < 6; i++) v->ph[i] = i == 1 ? v->r1 : i == 2 ? v->r2 : 0.0f;
    }
    v->s[6] = v->s[7] = v->s[8] = 1.0f;          /* every note is a new hit */
    v->s[9] = v->s[10] = v->s[11] = v->s[12] = 0.0f;
}

static void d_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i, step = (int)v->s[11];
    f32 p = b->k[0], gr = b->k[1], sw = b->k[2], sh = b->k[3], isr = b->isr;
    f32 pitch = v->pitch + b->bend, e1 = v->s[6], e2 = v->s[7], rs = v->s[8], gs = v->s[10], clk = v->s[9], sg = v->s[12];
    f32 dec1 = 0.999f, dec2 = 0.999f, drv = 1.0f, ex = 0.0f, ey = 0.0f, rate = 0.0f, ga = 0.0f, d, d1, fca = 8000.0f, qa = 1.0f;
    f32 fcb = 8000.0f, qb = 1.0f, nrm = LEVEL[algo];
    f32 pa = v->ph[0], pb = v->ph[1], pc = v->ph[2], pd = v->ph[3], pe = v->ph[4], pl = v->ph[5];
    Svf fa, fb;

    switch (algo) {
    case 0: dec1 = exp2fx(-(16.0f - 12.0f * sh) * isr); ex = 1.4f + 2.2f * sw; ey = (0.8f + 5.0f * p) * VEL_FM(v); drv = 1.0f + gr * 7.0f; break;       /* JAM */
    case 1:                                                                                                                                         /* WILD */
        pitch += 3.0f * p * e1; dec2 = exp2fx(-(34.0f - 22.0f * sh) * isr); rate = (8.0f + 32.0f * sw) * isr;
        fca = 500.0f * exp2fx(gr * 3.6f); qa = 1.2f; fcb = 5200.0f; qb = 1.2f; drv = 1.0f + gr * 2.0f;
        break;
    case 2:                                                                                                                                         /* TRIP */
        dec1 = exp2fx(-(14.0f - 10.0f * sh) * isr); ex = 0.09f + 0.16f * sw; fca = 260.0f * exp2fx(1.5f + 3.5f * p * e1 + 1.5f * sh); qa = 1.6f; drv = 1.0f + gr * 5.0f;
        clk += (f32)n * isr;
        if (!gs && clk > ex) { gs = 1.0f; e1 = 1.0f; }
        break;
    case 3:                                                                                                                                         /* CLOSET */
        dec1 = exp2fx(-(70.0f - 35.0f * gr) * isr); dec2 = exp2fx(-(9.0f + 8.0f * p) * isr); ex = 0.06f + 0.16f * sw;
        fca = clampf(mtof(pitch + 24.0f), 1400.0f, 7000.0f); qa = 2.0f + 5.0f * (1.0f - gr); fcb = mtof(pitch + 12.0f); qb = 9.0f; drv = 1.0f + gr * 4.0f;
        clk += (f32)n * isr;
        if (!gs && clk > ex) { gs = 1.0f; e1 = 1.0f; }
        break;
    case 4: pitch -= 7.0f * sw * e2; dec1 = exp2fx(-60.0f * isr); dec2 = exp2fx(-3.0f * isr); drv = 4.0f + gr * 30.0f; fca = 1200.0f + 3500.0f * sh; qa = 1.2f; break;   /* BLACK */
    case 5:                                                                                                                                         /* WHITE */
        rate = (9.0f + 24.0f * sw) * isr; dec1 = exp2fx(-(30.0f - 22.0f * sh) * isr); drv = 1.0f + gr * 8.0f;
        fca = 300.0f * exp2fx(1.5f + 4.0f * p * e1 + 1.5f * sh); qa = 1.8f;
        break;
    case 6: dec1 = exp2fx(-8.0f * isr); rate = (5.0f + 4.0f * sw) * isr; ex = 0.003f + 0.012f * sw; drv = 1.0f + gr * 5.0f; break;                  /* FAITH */
    case 7:                                                                                                                                         /* THERE */
        {
            f32 u = gr * 2.0f, fr = u - (f32)ifloor(u);
            int k = imin(ifloor(u), 2);
            fca = lerpf(VOW[k][0], VOW[k + 1][0], fr); fcb = lerpf(VOW[k][1], VOW[k + 1][1], fr); qa = 6.0f; qb = 8.0f;
        }
        rate = 5.2f * isr; ex = 0.002f + 0.01f * sw; ey = 0.004f + 0.012f * p;
        break;
    default:                                                                                                                                        /* DANGER */
        rate = b->bpm * (1.0f / 15.0f) * isr; drv = 2.0f + gr * 14.0f; dec1 = exp2fx(-(20.0f - 14.0f * sh) * isr);
        {
            f32 fi = fractf(clk), ge;
            int si = ifloor(clk) & 15;
            if (si & 1) fi -= 0.35f * sw;
            ge = (fi >= 0.0f && fi < 0.55f && ((GATE_PAT >> si) & 1u)) ? 1.0f : 0.0f;
            ga = ge;
            if (ge > 0.0f && gs == 0.0f) e1 = 1.0f;
            gs = ge > 0.0f ? 1.0f : 0.0f;
            fca = 160.0f * exp2fx(3.0f + 3.0f * p * e1); qa = 1.4f; fcb = 2000.0f + 1500.0f * p; qb = 8.0f;
        }
        break;
    }
    d = minf(mtof(pitch) * isr, 0.3f);
    d1 = d * (1.0f + 0.004f + 0.012f * p);
    if (algo == 8) clk += (f32)n * rate;
    svf_set(&fa, fca, qa, isr);
    svf_set(&fb, fcb, qb, isr);

    for (i = 0; i < n; i++) {
        f32 nz = noise_s(&v->u[0]), x = 0.0f, y = 0.0f, lo, bp, lo2, bp2, dv;
        switch (algo) {
        case 0:
            x = e1 * tsin(pa + ey * e1 * tsin(pb)) + 0.25f * tsin(pa) + nz * e1 * e1 * gr * 0.5f;
            y = softclip(x * drv) * 0.8f;
            pa += d; if (pa >= 1.0f) pa -= 1.0f;
            pb += d * ex; if (pb >= 1.0f) pb -= 1.0f;
            e1 *= dec1;
            break;
        case 1:
            pl += rate; if (pl >= 1.0f) pl -= 1.0f;
            x = pulse_bl(pa, d, 0.5f) + 0.8f * pulse_bl(pb, d * 1.26f, 0.5f);
            SVF_TICK(fa, &v->s[0], x, lo, bp);
            SVF_TICK(fb, &v->s[2], nz, lo2, bp2);
            y = softclip(lo * 0.7f * drv) + bp2 * (e2 * (0.7f + sh) + (pl < 0.35f ? 0.3f : 0.0f));
            pa += d; if (pa >= 1.0f) pa -= 1.0f;
            pb += d * 1.26f; if (pb >= 1.0f) pb -= 1.0f;
            e2 *= dec2;
            break;
        case 2:
            x = saw_bl(pa, d) + saw_bl(pb, d1) + 0.6f * saw_bl(pc, d * 2.0f) + 0.5f * saw_bl(pd, d * 1.4983f);
            SVF_TICK(fa, &v->s[0], x, lo, bp);
            y = softclip(lo * 0.5f * drv) * (0.25f + 0.75f * e1);
            pa += d; if (pa >= 1.0f) pa -= 1.0f;
            pb += d1; if (pb >= 1.0f) pb -= 1.0f;
            pc += d * 2.0f; if (pc >= 1.0f) pc -= 1.0f;
            pd += d * 1.4983f; if (pd >= 1.0f) pd -= 1.0f;
            e1 *= dec1;
            break;
        case 3:
            SVF_TICK(fa, &v->s[0], nz, lo, bp);
            SVF_TICK(fb, &v->s[2], nz, lo2, bp2);
            x = softclip(bp * 2.0f * drv) * e1 * 0.9f + tsin(pc) * e2 * (0.3f + 0.9f * p) + bp2 * sh * 1.2f;
            y = x;
            pc += mtof(pitch - 24.0f) * isr * (1.0f + 3.0f * p * e2); if (pc >= 1.0f) pc -= 1.0f;
            e1 *= dec1; e2 *= dec2;
            break;
        case 4:
            x = saw_bl(pa, d) + saw_bl(pb, d1) + 0.8f * saw_bl(pc, d * 1.4983f) + 0.6f * saw_bl(pd, d * 0.5f);
            x = softclip(softclip(x * 0.4f * drv) * 1.5f) + nz * e1 * p * 1.2f;
            SVF_TICK(fa, &v->s[0], x, lo, bp);
            y = lo * 0.8f;
            pa += d; if (pa >= 1.0f) pa -= 1.0f;
            pb += d1; if (pb >= 1.0f) pb -= 1.0f;
            pc += d * 1.4983f; if (pc >= 1.0f) pc -= 1.0f;
            pd += d * 0.5f; if (pd >= 1.0f) pd -= 1.0f;
            e1 *= dec1; e2 *= dec2;
            break;
        case 5: {
            f32 ds;
            pl += rate;
            if (pl >= 1.0f) { pl -= 1.0f; step = (step + 1) & 7; rs = exp2fx((f32)RIFF[step] * (1.0f / 12.0f)); e1 = 1.0f; }
            ds = minf(d * rs, 0.3f);
            x = pulse_bl(pa, ds, 0.3f) + 0.6f * saw_bl(pb, ds * 1.005f);
            SVF_TICK(fa, &v->s[0], x, lo, bp);
            y = softclip(lo * 0.9f * drv) * (0.3f + 0.7f * e1);
            pa += ds; if (pa >= 1.0f) pa -= 1.0f;
            pb += ds * 1.005f; if (pb >= 1.0f) pb -= 1.0f;
            e1 *= dec1;
            break;
        }
        case 6:
            pl += rate; if (pl >= 1.0f) pl -= 1.0f;
            dv = 1.0f + ex * tsin(pl);
            x = 0.6f * tsin(pa) + tsin(pb) + (0.3f + 0.7f * sh) * 0.6f * tsin(pc) + 0.5f * sh * tsin(pd) + 0.4f * sh * tsin(pe) + p * e1 * 1.5f * tsin(pd);
            y = softclip(x * 0.35f * drv);
            pa += d * 0.5f * dv; if (pa >= 1.0f) pa -= 1.0f;
            pb += d * dv; if (pb >= 1.0f) pb -= 1.0f;
            pc += d * 2.0f * dv; if (pc >= 1.0f) pc -= 1.0f;
            pd += d * 3.0f * dv; if (pd >= 1.0f) pd -= 1.0f;
            pe += d * 4.0f * dv; if (pe >= 1.0f) pe -= 1.0f;
            e1 *= dec1;
            break;
        case 7:
            pl += rate; if (pl >= 1.0f) pl -= 1.0f;
            dv = 1.0f + ex * tsin(pl);
            x = (saw_bl(pa, d * dv) + saw_bl(pb, d * dv * (1.0f + ey)) + saw_bl(pc, d * dv * (1.0f - ey * 1.3f)) + saw_bl(pd, d * dv * (1.0f + ey * 2.2f))) * 0.3f;
            SVF_TICK(fa, &v->s[0], x, lo, bp);
            SVF_TICK(fb, &v->s[2], x + nz * sh * 0.5f, lo2, bp2);
            y = bp * 1.2f + bp2 * (0.5f + 1.2f * sh);
            pa += d * dv; if (pa >= 1.0f) pa -= 1.0f;
            pb += d * dv * (1.0f + ey); if (pb >= 1.0f) pb -= 1.0f;
            pc += d * dv * (1.0f - ey * 1.3f); if (pc >= 1.0f) pc -= 1.0f;
            pd += d * dv * (1.0f + ey * 2.2f); if (pd >= 1.0f) pd -= 1.0f;
            break;
        default:
            sg += (ga - sg) * 0.05f;
            x = saw_bl(pa, d) + saw_bl(pb, d * 1.006f) + saw_bl(pc, d * 0.994f) + saw_bl(pd, d * 1.013f) + saw_bl(pe, d * 0.988f) + 0.8f * pulse_bl(pl, d * 0.5f, 0.5f);
            SVF_TICK(fa, &v->s[0], softclip(x * 0.25f * drv), lo, bp);
            SVF_TICK(fb, &v->s[2], nz, lo2, bp2);
            y = (lo + bp2 * e1 * sh * 1.5f) * (0.15f + 0.85f * sg);
            pa += d; if (pa >= 1.0f) pa -= 1.0f;
            pb += d * 1.006f; if (pb >= 1.0f) pb -= 1.0f;
            pc += d * 0.994f; if (pc >= 1.0f) pc -= 1.0f;
            pd += d * 1.013f; if (pd >= 1.0f) pd -= 1.0f;
            pe += d * 0.988f; if (pe >= 1.0f) pe -= 1.0f;
            pl += d * 0.5f; if (pl >= 1.0f) pl -= 1.0f;
            e1 *= dec1;
            break;
        }
        out[i] = y * nrm;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pc; v->ph[3] = pd; v->ph[4] = pe; v->ph[5] = pl;
    v->s[6] = e1; v->s[7] = e2; v->s[8] = rs; v->s[9] = clk; v->s[10] = gs; v->s[11] = (f32)step; v->s[12] = sg;
}

/* ---- picture ---------------------------------------------------------------------------- */
static const int8_t MK[8][2] = {{0, -32}, {36, -32}, {70, -26}, {82, -8}, {66, 12}, {38, 22}, {16, 26}, {0, 32}};   /* the mask's right half */
static f32 flare, lev_s, popv, pop;
static uint32_t seen_n;

static SMALL void d_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i;
    f32 t = vis->t, dt = vis->dt, p = vis->k[0], gr = vis->k[1], sw = vis->k[2], sh = vis->k[3];
    f32 fade = 0.3f + 0.7f * (f32)(int)(absf(2.0f * vis->algo_t - 1.0f) * 3.0f) * (1.0f / 3.0f), lev, poly[32], cx = 120.0f, cy = 126.0f;
    int ch = (int)(t * (2.0f + 6.0f * sw));

    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = (f32)(int)(sat(lev_s * 2.0f) * 4.0f) * 0.25f;
    if (vis->notes != seen_n) { seen_n = vis->notes; flare = 1.0f; popv += 1.5f; }
    flare = maxf(0.0f, flare - dt * 2.0f);
    spring_z(&pop, &popv, 0.0f, 16.0f, 0.3f, dt);

    /* the frame: a ring of marquee bulbs under a striped tent's scallops */
    g_ring(cx, cy - 6.0f, 108.0f, 2.0f, 0.75f * fade);
    g_ring(cx, cy - 6.0f, 99.0f, 1.0f, 0.3f * fade);
    for (i = 0; i < 24; i++) {
        f32 a = (f32)i * (1.0f / 24.0f);
        g_disc(cx + 104.0f * cos_turns(a), cy - 6.0f + 104.0f * sin_turns(a), 2.0f, ((i + ch) % 4 == 0 ? 0.95f : 0.3f) * fade);
    }
    for (i = 0; i < 8; i++) g_arc(32.0f + (f32)i * 25.0f, 20.0f, 12.5f, 0.0f, 0.5f, 1.4f, 0.75f * fade);
    g_line(120.0f, 2.0f, 120.0f, 12.0f, 1.4f, 0.75f * fade);

    /* the mask: gold, with its eyes cut out and a jewel on the brow */
    for (i = 0; i < 8; i++) {
        poly[i * 2] = cx + (f32)MK[i][0]; poly[i * 2 + 1] = cy + (f32)MK[i][1];
        if (i && i < 7) { poly[(14 - i) * 2] = cx - (f32)MK[i][0]; poly[(14 - i) * 2 + 1] = cy + (f32)MK[i][1]; }
    }
    for (i = 0; i < 2; i++) {                    /* (g_fill takes eight corners: a half at a time) */
        f32 hf[16], s = i ? -1.0f : 1.0f;
        int k;
        for (k = 0; k < 8; k++) { hf[k * 2] = cx + s * (f32)MK[k][0]; hf[k * 2 + 1] = cy + (f32)MK[k][1]; }
        g_fillv(hf, 8, cy - 32.0f, 0.5f * fade, cy + 32.0f, 0.2f * fade);
    }
    g_poly(poly, 14, 1, 1.6f, 1.0f * fade);
    g_line(cx + 82.0f, cy - 8.0f, cx + 98.0f, cy - 30.0f, 1.4f, 0.95f * fade);
    g_line(cx - 82.0f, cy - 8.0f, cx - 98.0f, cy - 30.0f, 1.4f, 0.95f * fade);
    g_arc(cx + 20.0f, cy + 16.0f, 22.0f, 0.55f, 0.85f, 1.2f, 0.45f * fade);
    g_arc(cx - 20.0f, cy + 16.0f, 22.0f, 0.15f, 0.45f, 1.2f, 0.45f * fade);
    g_mode(G_PAINT);
    g_ellipse(cx - 26.0f, cy - 4.0f, 16.0f, 8.0f, 0.0f, 0.0f);
    g_ellipse(cx + 26.0f, cy - 4.0f, 16.0f, 8.0f, 0.0f, 0.0f);
    g_mode(G_MAX);
    g_ellipse(cx - 26.0f, cy - 4.0f, 16.0f, 8.0f, 1.4f, 0.95f * fade);
    g_ellipse(cx + 26.0f, cy - 4.0f, 16.0f, 8.0f, 1.4f, 0.95f * fade);
    g_disc(cx - 26.0f, cy - 4.0f, 3.0f + 3.0f * lev + 2.0f * flare, (0.7f + 0.3f * lev) * fade);
    g_disc(cx + 26.0f, cy - 4.0f, 3.0f + 3.0f * lev + 2.0f * flare, (0.7f + 0.3f * lev) * fade);
    g_disc(cx, cy - 26.0f, 3.5f + pop, 0.9f * fade);
    if (flare > 0.0f) g_ring(cx, cy - 26.0f, 6.0f + 40.0f * (1.0f - flare), 1.2f, 0.6f * flare * fade);

    switch (algo) {
    case 0:                                      /* JAM: gears */
        for (i = 0; i < 2; i++) {
            f32 gx = i ? 202.0f : 38.0f, r = (f32)(int)(t * 2.0f * (1.0f + p)) * 0.0625f * (i ? -1.0f : 1.0f);
            int k;
            g_ring(gx, 206.0f, 14.0f, 2.0f, 0.8f * fade);
            for (k = 0; k < 8; k++) g_line(gx + 14.0f * cos_turns(r + (f32)k * 0.125f), 206.0f + 14.0f * sin_turns(r + (f32)k * 0.125f), gx + 20.0f * cos_turns(r + (f32)k * 0.125f), 206.0f + 20.0f * sin_turns(r + (f32)k * 0.125f), 2.4f, 0.8f * fade);
        }
        break;
    case 1:                                      /* WILD: glass cracks */
        for (i = 0; i < 5; i++) {
            f32 a = 0.05f + (f32)i * 0.19f, l = 20.0f + 50.0f * sh + 10.0f * (f32)(i & 1);
            g_line(cx + 14.0f, cy - 14.0f, cx + 14.0f + l * cos_turns(a), cy - 14.0f + l * sin_turns(a), 1.0f, 0.8f * fade);
        }
        break;
    case 2:                                      /* TRIP: gold and sand, pyramids */
        for (i = 0; i < 2; i++) {
            f32 px = i ? 196.0f : 44.0f;
            poly[0] = px - 26.0f; poly[1] = 214.0f; poly[2] = px; poly[3] = 176.0f - 10.0f * (f32)i; poly[4] = px + 26.0f; poly[5] = 214.0f;
            g_fill(poly, 3, 0.3f * fade);
            g_poly(poly, 3, 1, 1.4f, 0.8f * fade);
        }
        g_line(0.0f, 214.0f, 240.0f, 214.0f, 1.2f, 0.35f * fade);
        break;
    case 3:                                      /* CLOSET: finger snaps */
        for (i = 0; i < 6; i++) {
            f32 a = (f32)i * (1.0f / 6.0f), r = 10.0f + 16.0f * flare;
            g_line(206.0f + 4.0f * cos_turns(a), 190.0f + 4.0f * sin_turns(a), 206.0f + r * cos_turns(a), 190.0f + r * sin_turns(a), 1.2f, (0.7f + 0.3f * flare) * fade);
            g_line(34.0f - 4.0f * cos_turns(a), 190.0f + 4.0f * sin_turns(a), 34.0f - r * cos_turns(a), 190.0f + r * sin_turns(a), 1.2f, (0.7f + 0.3f * flare) * fade);
        }
        break;
    case 4:                                      /* BLACK: lightning */
        for (i = 0; i < 2; i++) {
            f32 s = i ? -1.0f : 1.0f, x0 = cx + s * 104.0f;
            poly[0] = x0; poly[1] = 70.0f; poly[2] = x0 - s * 10.0f; poly[3] = 108.0f; poly[4] = x0 + s * 4.0f; poly[5] = 108.0f; poly[6] = x0 - s * 8.0f; poly[7] = 160.0f;
            g_poly(poly, 4, 0, 2.0f, (0.7f + 0.3f * flare) * fade);
        }
        break;
    case 5:                                      /* WHITE: speed lines */
        for (i = 0; i < 5; i++) {
            f32 x = fractf((f32)(int)(t * (8.0f + 20.0f * sw)) * 0.07f * (1.0f + (f32)i * 0.3f) + (f32)i * 0.2f) * 300.0f - 30.0f, y = 182.0f + (f32)i * 9.0f;
            g_line(x, y, x + 34.0f, y, 1.4f, 0.8f * fade);
        }
        break;
    case 6:                                      /* FAITH: a halo and rays of light from above */
        g_ring(cx, cy - 56.0f, 22.0f, 2.0f, (0.75f + 0.25f * lev) * fade);
        for (i = 0; i < 5; i++) g_beam(cx, 4.0f, cx + (f32)(i - 2) * 46.0f, 236.0f, 2.0f, 16.0f, (0.1f + 0.15f * lev) * fade, 0.0f, 1.0f);
        break;
    case 7:                                      /* THERE: candles */
        for (i = 0; i < 7; i++) {
            f32 x = 36.0f + (f32)i * 28.0f, fl = (f32)(int)(2.0f * sin_turns(t * 0.7f + (f32)i * 0.37f));
            g_line(x, 214.0f, x, 228.0f, 3.0f, 0.4f * fade);
            g_ellipse(x + fl * 0.5f, 208.0f, 2.2f, 4.5f, 0.0f, (0.75f + 0.25f * lev) * fade);
        }
        break;
    default:                                     /* DANGER: hazard stripes and a warning sign that blinks */
        for (i = 0; i < 12; i++) g_line(10.0f + (f32)i * 20.0f, 232.0f, 26.0f + (f32)i * 20.0f, 214.0f, 4.0f, 0.5f * fade);
        poly[0] = 26.0f; poly[1] = 70.0f; poly[2] = 44.0f; poly[3] = 70.0f; poly[4] = 35.0f; poly[5] = 52.0f;
        g_poly(poly, 3, 1, 1.6f, (vis->beat < 0.5f ? 0.95f : 0.4f) * fade);
        g_line(35.0f, 56.0f, 35.0f, 64.0f, 1.6f, (vis->beat < 0.5f ? 0.95f : 0.4f) * fade);
        break;
    }
    (void)gr;
}

const InstDef inst_dangerous = {
    "DANGEROUS",
    {236, 186, 64},
    {"PUNCH", "GRIT", "SWING", "SHINE"},
    {"JAM", "WILD", "TRIP", "CLOSET", "BLACK", "WHITE", "FAITH", "THERE", "DANGER"},
    {{45, 55, 40, 30}, 0, {6, 60, 100, 78}, {0, 55, 0, 0}, {0, 3, 10, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    d_block, d_note, d_render, 0, d_draw,
};
