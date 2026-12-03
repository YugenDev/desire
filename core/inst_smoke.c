/* SMOKE: inspired by "Smoke" (Caroline Polachek, Desire, I Want to Turn Into You): the video's volcanic
 * stage, smoke rising, glowing red symbols, a dance like an exorcism. Dark, hazy, hypnotic: detuned
 * oscillators through a resonant filter, a band of noise "smoke" drifting beside them, and the sparse
 * crackle of embers. The picture is a volcano with smoke curling up from its crater; every note
 * flares a sigil in the sky.
 *
 *   K1 SMOKE   the noise band (breath, in CHANT)       more plumes
 *   K2 HEAT    the filter opens, the drive              the crater glows, the lava runs
 *   K3 RITUAL  detune, wobble, rate of the pulse        more sigils in the sky
 *   K4 ASH     ember crackle (and decimation, ASH)      ash falls
 *
 * HAZE a breathy pad, EMBER a pulse that glows and dies, INCENSE FM bell smoke, ASH the same, decimated,
 * CHANT a vowel voice, SIGNAL a siren pulse, EXORCIS a gritty lead that will not hold its pitch,
 * VOLCANO a rumbling detuned bass-lead, INFERNO (the ninth) a huge distorted supersaw.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[NALGO] = {0.95f, 0.42f, 0.49f, 0.77f, 1.07f, 0.45f, 0.4f, 0.61f, 0.54f};
static const f32 VOW[5][2] = {{320.0f, 800.0f}, {450.0f, 850.0f}, {800.0f, 1200.0f}, {500.0f, 1900.0f}, {300.0f, 2200.0f}};   /* U O A E I */
static const f32 DET[5] = {0.0f, 0.0085f, -0.0095f, 0.0185f, -0.0175f};

static void smoke_block(const Blk *b) { (void)b; }

static void smoke_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0x5A0E5A0Eu + v->idx * 3571u;
    if (!v->u[1]) v->u[1] = 0x9E3779B9u + v->idx * 977u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 14; i++)
            v->s[i] = 0.0f;
        v->ph[0] = 0.0f;
        v->ph[1] = v->r1;
        v->ph[2] = v->r2;
        v->ph[3] = 0.0f;
        v->ph[4] = 0.5f * v->r1;
        v->ph[5] = 0.0f;
    }
}

static void smoke_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i;
    f32 sm = b->k[0], ht = b->k[1], rt = b->k[2], as = b->k[3], age = v->age;
    f32 pitch = v->pitch + b->bend, q = 1.4f, fe = 0.0f, d, d1, d2, hr = 0.0f, lfr = 0.0f, g;
    f32 pa = v->ph[0], pb = v->ph[1], pc = v->ph[2], pd = v->ph[3], pe = v->ph[4], pl = v->ph[5];
    f32 held = v->s[7], sub = 0.0f, idx = 0.0f, wob = 0.0f, f1 = 0.0f, f2 = 0.0f, nrm = LEVEL[algo];
    uint32_t thr = 3u + (uint32_t)(as * as * 80.0f);
    Svf fa, fb;

    switch (algo) {
    case 0: fe = 0.9f * (1.0f - exp2fx(-age * 1.5f)); q = 1.1f; pitch += 0.1f * tsin(age * 4.6f + v->r1) * sat(age); break;   /* HAZE */
    case 1: fe = 2.6f * exp2fx(-age * 3.0f) - 0.5f; q = 2.4f; thr *= 2u; break;                                               /* EMBER */
    case 2: fe = 1.4f; q = 0.9f; idx = (0.3f + ht * 2.4f) * VEL_FM(v) * (0.4f + 0.6f * exp2fx(-age * 0.8f)); break;           /* INCENSE */
    case 3: fe = 0.6f * exp2fx(-age * 2.0f); q = 1.3f; hr = 0.45f * exp2fx(-as * 4.2f); break;                                /* ASH */
    case 4: pitch += 0.3f * tsin(age * 5.5f) * sat(age * 1.2f); break;                                                         /* CHANT */
    case 5: q = 2.0f; lfr = (1.2f + rt * 8.0f) * b->isr; fe = 0.8f; break;                                                    /* SIGNAL */
    case 6:                                                                                                                    /* EXORCIS */
        if (v->s[11] <= 0.0f) { v->s[12] = rng_s(&v->u[1]); v->s[11] = 6.0f + 8.0f * rng_f(&v->u[1]); }
        v->s[11] -= 1.0f;
        v->s[10] += (v->s[12] - v->s[10]) * 0.2f;
        wob = v->s[10] * (0.15f + 0.9f * rt) - 1.5f * exp2fx(-age * 12.0f);
        pitch += wob;
        lfr = 6.3f * b->isr;
        q = 2.8f; fe = 1.5f * exp2fx(-age * 4.0f);
        break;
    case 7:                                                                                                                    /* VOLCANO */
        pitch -= 12.0f; q = 2.0f; sub = 0.6f;
        fe = 1.4f * (1.0f - exp2fx(-age * 2.0f)) + 0.9f * rt * tsin(age * (0.9f + rt * 3.1f) + v->r1);
        break;
    default: pitch += 0.0f; q = 1.0f; fe = 2.0f; break;                                                                       /* INFERNO */
    }
    d = minf(mtof(pitch) * b->isr, 0.3f);
    d1 = d * (1.0f + 0.004f + 0.014f * rt);
    d2 = d * (1.0f - 0.0055f - 0.018f * rt);
    g = 1.2f + ht * 4.0f;
    if (algo == 8) g = 2.0f + ht * 8.0f;
    if (algo == 4) {
        f32 u = sat(rt * 0.75f + 0.125f + 0.125f * tsin(age * 0.4f + v->r1)) * 4.0f, sc = 0.75f + ht * 0.7f, fr = u - (f32)ifloor(u);
        int k = imin(ifloor(u), 3);
        f1 = lerpf(VOW[k][0], VOW[k + 1][0], fr) * sc;
        f2 = lerpf(VOW[k][1], VOW[k + 1][1], fr) * sc;
        svf_set(&fa, f1, 6.0f, b->isr);
        svf_set(&fb, f2, 8.0f, b->isr);
    } else {
        svf_set(&fa, 110.0f * exp2fx(ht * 6.3f + fe + (pitch - 60.0f) * (1.0f / 24.0f)), q, b->isr);
        svf_set(&fb, 200.0f * exp2fx(ht * 3.0f + 1.0f * tsin(age * 0.37f + v->r2)), 2.5f, b->isr);
    }

    for (i = 0; i < n; i++) {
        f32 x, lo, bp, nz = noise_s(&v->u[0]), cr, y, di = d;
        if (lfr > 0.0f) {
            pl += lfr; if (pl >= 1.0f) pl -= 1.0f;
            if (algo == 5) di = d * (1.0f + (0.01f + 0.07f * rt) * tsin(pl));
        }
        switch (algo) {
        case 0: x = (saw_bl(pa, d) + saw_bl(pb, d1) + saw_bl(pc, d2)) * 0.33f; break;
        case 1: x = pulse_bl(pa, d, 0.5f - 0.3f * (0.5f + 0.5f * tsin(age * 1.7f + v->r1))) * 0.7f + 0.5f * tsin(pb); break;
        case 2: x = tsin(pa + idx * 0.5f * tsin(pb)) + 0.5f * rt * tsin(pc + 0.2f * idx * tsin(pa)); break;
        case 3:
            pe += hr; if (pe >= 1.0f) { pe -= 1.0f; held = saw_bl(pa, d) * 0.6f + saw_bl(pb, d1) * 0.4f; }
            x = held;
            break;
        case 4: x = saw_bl(pa, d) + nz * sm * 1.2f; break;
        case 5: x = pulse_bl(pa, di, 0.5f) * (0.65f + 0.35f * tsin(pl - 0.25f)); break;
        case 6:
            x = saw_bl(pa, d) * 0.7f + pulse_bl(pb, d * 0.5f, 0.3f) * 0.4f;
            x = softclip(x * g) * (1.0f - as * 0.6f * (0.5f + 0.5f * tsin(pc)));
            break;
        case 7: x = (saw_bl(pa, d) + saw_bl(pb, d1) + saw_bl(pc, d2)) * 0.33f + sub * tsin(pd); break;
        default:
            x = saw_bl(pa, d) + saw_bl(pb, d * (1.0f + DET[1] * (0.35f + 1.3f * rt))) + saw_bl(pc, d * (1.0f + DET[2] * (0.35f + 1.3f * rt)))
                + saw_bl(pd, d * (1.0f + DET[3] * (0.35f + 1.3f * rt))) + saw_bl(pe, d * (1.0f + DET[4] * (0.35f + 1.3f * rt)));
            x = softclip(x * 0.2f * g);
            break;
        }
        SVF_TICK(fa, &v->s[0], x, lo, bp);
        if (algo == 4) {                         /* the vowel's two formants, the breath through both */
            f32 lo2, bp2;
            SVF_TICK(fb, &v->s[2], x, lo2, bp2);
            y = bp * 0.3f + bp2 * 0.2f;
        } else {
            f32 lo2, bp2;
            SVF_TICK(fb, &v->s[2], nz, lo2, bp2);
            y = lo + bp2 * sm * 1.1f;            /* the smoke: a band of noise drifting beside the tone */
        }
        if ((v->u[0] & 8191u) < thr) v->s[6] = 0.3f + 0.7f * (f32)((v->u[0] >> 13) & 255u) * (1.0f / 255.0f);
        cr = v->s[6] * nz * (0.15f + 0.5f * as);
        v->s[6] *= 0.85f;
        if (algo == 8) y = softclip(y * 1.5f) * 0.8f;
        out[i] = (y + cr) * nrm;
        pa += d; if (pa >= 1.0f) pa -= 1.0f;
        pb += algo == 1 ? d * 0.5f : algo == 2 ? d * 2.0f : d1; if (pb >= 1.0f) pb -= 1.0f;
        pc += algo == 2 ? d * 2.003f : algo == 6 ? d * 2.01f : d2; if (pc >= 1.0f) pc -= 1.0f;
        pd += algo == 7 ? d * 0.5f : d * (1.0f + DET[3] * (0.35f + 1.3f * rt)); if (pd >= 1.0f) pd -= 1.0f;
        pe += algo == 3 ? 0.0f : d * (1.0f + DET[4] * (0.35f + 1.3f * rt)); if (pe >= 1.0f && algo != 3) pe -= 1.0f;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pc; v->ph[3] = pd; v->ph[4] = pe; v->ph[5] = pl;
    v->s[7] = held;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define NPUFF 10
#define NASH 20
static struct { f32 x, y, ph; } pf[NPUFF];       /* a plume's puffs: y is how far up, 0..1 */
static struct { f32 x, y, vx, vy; } ash[NASH];
static f32 flare[NVOICE], lev_s, pop, popv;
static uint32_t sn[NVOICE], seen_n;
static int inited;

/* one sigil: a circle with a mark in it */
static APART void sigil(f32 x, f32 y, f32 r, int kind, f32 rot, f32 a)
{
    f32 p[6];
    int i;
    g_ring(x, y, r, 1.3f, a);
    switch (kind) {
    case 0: g_line(x - r, y, x + r, y, 1.2f, a); g_line(x, y - r, x, y + r, 1.2f, a); break;
    case 1: case 3:
        for (i = 0; i < 3; i++) {
            f32 t = rot + (f32)i * (1.0f / 3.0f) + (kind == 3 ? 0.5f : 0.0f);
            p[i * 2] = x + r * 0.9f * cos_turns(t);
            p[i * 2 + 1] = y + r * 0.9f * sin_turns(t);
        }
        g_poly(p, 3, 1, 1.2f, a);
        if (kind == 3) g_disc(x, y, 1.6f, a);
        break;
    case 2: g_ellipse(x, y, r * 0.8f, r * 0.38f, 1.2f, a); g_disc(x, y, r * 0.22f, a); break;
    default: g_line(x - r * 0.7f, y - r * 0.7f, x + r * 0.7f, y + r * 0.7f, 1.2f, a); g_line(x - r * 0.7f, y + r * 0.7f, x + r * 0.7f, y - r * 0.7f, 1.2f, a);
        g_disc(x, y, 1.8f, a);
        break;
    }
}

/* ash falls, embers rise, lava is thrown up from the crater (INFERNO) */
static APART void speck(int i, int algo, f32 cx, f32 cy, int fresh, uint32_t *r)
{
    if (algo == 8) {
        ash[i].x = cx + rng_s(r) * 10.0f; ash[i].y = cy;
        ash[i].vx = rng_s(r) * 34.0f; ash[i].vy = -(70.0f + 100.0f * rng_f(r));
    } else if (algo == 1) {
        ash[i].x = 40.0f + 160.0f * rng_f(r); ash[i].y = fresh ? 200.0f * rng_f(r) : 214.0f;
        ash[i].vx = rng_s(r) * 12.0f; ash[i].vy = -(14.0f + 30.0f * rng_f(r));
    } else {
        ash[i].x = 240.0f * rng_f(r); ash[i].y = fresh ? 210.0f * rng_f(r) : -4.0f;
        ash[i].vx = rng_s(r) * 6.0f; ash[i].vy = 8.0f + 16.0f * rng_f(r);
    }
}

static SMALL void smoke_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, np, na, nr;
    f32 dt = vis->dt, t = vis->t, sm = vis->k[0], ht = vis->k[1], rt = vis->k[2], as = vis->k[3];
    f32 fade = 0.3f + 0.7f * absf(2.0f * vis->algo_t - 1.0f), lev, cx = 120.0f, cy = 150.0f, hw = 16.0f, ox = 120.0f, curl = 20.0f, cs = 0.7f;
    f32 poly[8], glow;
    uint32_t *r = vis->rng;

    if (vis->fresh || !inited) {
        inited = 1;
        for (i = 0; i < NPUFF; i++) { pf[i].y = (f32)i / (f32)NPUFF; pf[i].x = rng_s(r); pf[i].ph = rng_f(r); }
        for (i = 0; i < NASH; i++) speck(i, algo, cx, cy, 1, r);
        seen_n = vis->notes;
    }
    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = sat(lev_s * 2.0f);
    if (vis->notes != seen_n) { seen_n = vis->notes; popv += 2.2f; }
    spring_z(&pop, &popv, 0.0f, 18.0f, 0.3f, dt);
    if (algo == 7) { cy = 126.0f; hw = 24.0f; }
    if (algo == 8) { cy = 140.0f; hw = 20.0f; }
    switch (algo) {
    case 0: curl = 30.0f; cs = 0.5f; break;
    case 2: curl = 42.0f; ox = 62.0f; break;
    case 6: curl = 56.0f; cs = 1.4f; break;
    default: break;
    }
    glow = 0.2f + 0.5f * ht;

    /* the volcano: its flanks, the crater's glow, the lava running down */
    poly[0] = -10.0f; poly[1] = 214.0f; poly[2] = cx - hw; poly[3] = cy; poly[4] = cx + hw; poly[5] = cy; poly[6] = 250.0f; poly[7] = 214.0f;
    g_fillv(poly, 4, cy, 0.0f, 214.0f, 0.14f * fade);
    g_poly(poly, 4, 0, 1.4f, 0.45f * fade);
    g_line(0.0f, 214.0f, 240.0f, 214.0f, 1.3f, 0.35f * fade);
    g_glow(cx, cy - 2.0f, 24.0f + 12.0f * ht, glow * (0.7f + 0.3f * lev) * fade);
    for (i = 0; i < 3; i++) {
        f32 s = (f32)(i - 1), pulse = 0.55f + 0.45f * sin_turns(t * 0.3f + (f32)i * 0.31f);
        g_beam(cx + s * hw * 0.6f, cy + 2.0f, cx + s * (hw + 22.0f + 18.0f * ht), 212.0f, 3.0f, 1.0f, ht * pulse * 0.8f * fade, 0.0f, 0.8f);
    }
    if (algo == 5)                               /* SIGNAL: the siren's rings go out from the crater */
        for (i = 0; i < 3; i++) {
            f32 p = fractf(t * 0.5f * (0.4f + rt) + (f32)i * (1.0f / 3.0f));
            g_ring(cx, cy - 4.0f, 8.0f + p * 110.0f, 1.2f, 0.45f * (1.0f - p) * (0.3f + lev) * fade);
        }

    /* smoke: soft puffs going up, curling */
    np = algo == 2 ? 6 : 3 + (int)(sm * 7.0f);
    for (i = 0; i < np; i++) {
        f32 y = pf[i].y, w = y < 0.15f ? y * (1.0f / 0.15f) : (1.0f - y) * (1.0f / 0.85f);
        f32 px = ox + pf[i].x * 12.0f + curl * y * sin_turns(pf[i].ph + y * cs * 1.8f + t * 0.05f) + 14.0f * y;
        f32 py = (algo == 2 ? 208.0f : cy) - y * (algo == 2 ? 190.0f : cy - 10.0f);
        pf[i].y += dt * (0.1f + 0.07f * sm + 0.08f * lev);
        if (pf[i].y >= 1.0f) { pf[i].y = 0.0f; pf[i].x = rng_s(r); pf[i].ph = rng_f(r); }
        g_glow(px, py, 7.0f + y * (algo == 2 ? 12.0f : 16.0f), (0.16f + 0.3f * sm) * w * fade);
    }

    /* ash, embers, fire */
    na = algo == 3 ? NASH : algo == 8 ? 8 + (int)(ht * 12.0f) : algo == 1 ? 4 + (int)(as * 16.0f) : (int)(as * 14.0f);
    for (i = 0; i < na; i++) {
        f32 a = 0.35f + 0.4f * sat(lev + as);
        ash[i].x += ash[i].vx * dt + 6.0f * dt * sin_turns(t * 0.3f + (f32)i * 0.37f);
        ash[i].y += ash[i].vy * dt;
        if (algo == 8) {
            ash[i].vy += 170.0f * dt;
            if (ash[i].y > cy + 4.0f) speck(i, algo, cx, cy, 0, r);
            g_disc(ash[i].x, ash[i].y, 1.5f, fade);
        } else {
            if (ash[i].y > 216.0f || ash[i].y < -6.0f) speck(i, algo, cx, cy, 0, r);
            g_disc(ash[i].x, ash[i].y, algo == 1 ? 1.1f : 0.9f, a * fade);
        }
    }

    /* the sigils: one flares for every note, and the ritual hangs more of them in the sky */
    for (i = 0; i < NVOICE; i++) {
        const VVoice *v = &vis->v[i];
        f32 x, y, e = v->env;
        if (v->serial != sn[i]) { sn[i] = v->serial; flare[i] = 1.0f; }
        flare[i] = maxf(0.0f, flare[i] - dt * 1.6f);
        if (!v->on || e < 0.02f) continue;
        x = 22.0f + clampf((v->pitch - 36.0f) * (1.0f / 60.0f), 0.0f, 1.0f) * 196.0f;
        y = 46.0f + 26.0f * (f32)(i % 3);
        if (algo == 6) { x += 3.0f * sin_turns(t * 9.0f + (f32)i); y += 3.0f * sin_turns(t * 11.0f + (f32)i * 1.7f); }
        sigil(x, y, 6.0f + 9.0f * flare[i] + 5.0f * e + 2.0f * pop, v->note % 5, t * 0.08f + (f32)v->note, minf(1.0f, 0.2f + 0.5f * e + 0.6f * flare[i]) * fade);
    }
    nr = (int)(rt * 5.99f);
    for (i = 0; i < nr; i++) {
        f32 x = 28.0f + ((f32)i + 0.5f) * (184.0f / (f32)nr), y = 24.0f + 12.0f * sin_turns((f32)i * 0.37f + t * 0.05f);
        if (algo == 4) { x = 120.0f + 80.0f * cos_turns(t * 0.04f + (f32)i / (f32)nr); y = 90.0f + 44.0f * sin_turns(t * 0.04f + (f32)i / (f32)nr); }
        if (algo == 6) x += 2.0f * sin_turns(t * 9.0f + (f32)i * 2.1f);
        sigil(x, y, 8.0f, i % 5, t * 0.05f + (f32)i, (0.14f + 0.14f * lev) * fade);
    }
}

const InstDef inst_smoke = {
    "SMOKE",
    {255, 84, 60},
    {"SMOKE", "HEAT", "RITUAL", "ASH"},
    {"HAZE", "EMBER", "INCENSE", "ASH", "CHANT", "SIGNAL", "EXORCIS", "VOLCANO", "INFERNO"},
    {{45, 55, 40, 30}, 0, {6, 60, 100, 78}, {0, 55, 0, 0}, {0, 3, 10, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    smoke_block, smoke_note, smoke_render, 0, smoke_draw,
};
