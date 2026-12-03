/* FERRIS: inspired by Sylvan Esso, "Free Love" (2020). The record is sparkling staccato synth plucks, a burbling
 * rubbery bass, a jump-rope melody, whispered beatless chords ("Free"), a marching glitch that falls into
 * distortion ("Make It Easy") and wobbling synths ("Numb"). The cover is a figure leaning out of a city window at
 * night, watching a wildfire (the Saddleridge Fire) under a hazy orange sky, a ferris wheel turning ("Ferris
 * Wheel"). The picture is that window: a dark skyline, a burning ridge, the wheel, a generic silhouette.
 *
 *   K1 SPARK   FM index and the glass partial on top       the gondolas and the city lights glow brighter
 *   K2 BOUNCE  rate of the hop, chop, wobble or arpeggio   the wheel turns faster, the rope swings faster
 *   K3 RUBBER  a pitch slide into every note, and a sub    the flames and embers rise higher
 *   K4 HAZE    a detuned shimmer layer and breath noise    the sky and the smoke thicken
 *
 * FERRIS staccato FM plucks, ROOFTOP a pulse that skips an octave like a rope, FREE whispered chords with no beat,
 * EASY ("Make It Easy") a marching gate that sinks into distortion, NUMB detuned saws that wobble, WHATIF a rubbery burbling bass,
 * RUNAWAY a glass arpeggio, RING mallets with chorus.
 * (Hidden: five notes down at once, the wheel spins up and fireworks go off over the city.)
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LV[NALGO] = {0.55f, 0.6f, 0.5f, 0.5f, 0.5f, 0.6f, 0.5f, 0.55f, 0.0f};
static const f32 MR[8] = {2.0f, 1.0f, 2.0f, 1.0f, 1.0f, 1.0f, 3.5f, 4.0f};     /* the modulator's ratio */
static const int8_t ARP[8] = {0, 7, 12, 16, 19, 16, 12, 7};

static void ferris_block(const Blk *b) { (void)b; }

static void ferris_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    if (!v->u[0]) v->u[0] = 0xF3221550u + v->idx * 7919u;
    if (v->env < 0.001f) {
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        for (i = 0; i < 4; i++) v->s[i] = 0.0f;
    }
}

static void ferris_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i;
    f32 sp = b->k[0], bn = b->k[1], rb = b->k[2], hz = b->k[3], age = v->age;
    f32 rate = 2.5f + 11.0f * bn, ph = age * rate, fr = fractf(ph), vf = VEL_FM(v);
    f32 pitch = v->pitch + b->bend + rb * 9.0f * exp2fx(-age * 16.0f);
    f32 w = tsin(age * (0.7f + 7.0f * bn) + v->r1), am = 1.0f, idx = 0.0f, cut = 2000.0f, q = 1.0f, drv = 1.0f;
    f32 d, db, ds, dm, rc = 0.9965f, sk, sub, sh, amp0 = v->s[3], damp;
    f32 pa = v->ph[0], pb = v->ph[1], pm = v->ph[2], ps = v->ph[3], pu = v->ph[4], pc = v->ph[5], nlp = v->s[2];
    Svf f;

    switch (algo) {
    case 0:                                      /* staccato plucks, chopped */
        am = exp2fx(-age * 7.0f) * (1.0f - (0.25f + 0.5f * bn) * (fr > 0.6f ? 1.0f : 0.0f));
        idx = (0.5f + 3.2f * sp) * vf * exp2fx(-age * 14.0f);
        break;
    case 1:                                      /* the rope: every hop an octave over the last, each a tap */
        pitch += 12.0f * (f32)((int)ph & 1);
        am = exp2fx(-fr * 5.0f - age);
        cut = 500.0f * exp2fx(1.0f + 3.5f * sp);
        q = 1.2f;
        break;
    case 2:                                      /* a whispered chord: a breath in, no hit */
        am = (1.0f - exp2fx(-age * 3.0f)) * (0.75f + 0.25f * w);
        cut = mtof(pitch) * 3.0f;
        q = 3.0f;
        rc = 1.4983f;
        break;
    case 3:                                      /* the march: a gate, and the drive grows */
        am = exp2fx(-age * 1.5f) * (fr < 0.6f ? 1.0f : 0.15f);
        drv = 1.0f + (1.5f + 6.0f * sp) * (1.0f - exp2fx(-age * 3.0f));
        cut = 700.0f * exp2fx(1.0f + 3.0f * sp);
        break;
    case 4:                                      /* the wobble: pitch and filter */
        pitch += 0.18f * w;
        am = 0.85f * exp2fx(-age * 0.5f);
        cut = 500.0f * exp2fx(1.5f + 3.0f * sp + 1.5f * w);
        break;
    case 5:                                      /* rubbery bass: it burbles in its filter */
        pitch += -12.0f + 1.5f * tsin(age * rate * 0.5f);
        am = exp2fx(-age * 1.6f);
        cut = 150.0f * exp2fx(1.5f + 2.5f * sp + 1.2f * tsin(ph * 0.5f + v->r2));
        q = 2.5f;
        break;
    case 6:                                      /* a glass arpeggio, a step a tap */
        pitch += (f32)ARP[(int)ph & 7];
        am = exp2fx(-fr * 5.5f - age * 0.8f);
        idx = (0.4f + 2.6f * sp) * vf * exp2fx(-fr * 7.0f);
        break;
    default:                                     /* mallets with a tremolo */
        am = exp2fx(-age * 3.0f) * (1.0f - (0.15f + 0.4f * bn) * (0.5f + 0.5f * w));
        idx = (0.4f + 2.2f * sp) * vf * exp2fx(-age * 9.0f);
        break;
    }
    d = minf(mtof(pitch) * b->isr, 0.3f);
    db = d * (1.0f + 0.003f + 0.012f * hz);
    ds = d * 4.0f;
    dm = d * MR[algo];
    sk = ds < 0.4f ? sp * 0.25f * exp2fx(-age * 12.0f) : 0.0f;
    sub = rb * 0.5f;
    sh = 0.04f + 0.4f * hz;
    idx = minf(idx, 0.2f / d);
    svf_set(&f, cut, q, b->isr);
    damp = (am - amp0) / (f32)n;

    for (i = 0; i < n; i++) {
        f32 x, lo, bp, nz = noise_s(&v->u[0]);
        nlp += (nz - nlp) * 0.3f;
        switch (algo) {
        case 0: case 6: case 7:
            x = tsin(pa + idx * tsin(pm));
            break;
        case 1:
            x = pulse_bl(pa, d, 0.28f);
            SVF_TICK(f, &v->s[0], x, lo, bp);
            x = lo * 0.8f;
            break;
        case 2:
            x = 0.3f * (tsin(pa) + 0.7f * tsin(pc) + 0.5f * tsin(pm));
            SVF_TICK(f, &v->s[0], nz, lo, bp);
            x += bp * 1.2f;
            break;
        case 3:
            x = softclip((saw_bl(pa, d) * 0.6f + pulse_bl(pb, db, 0.5f) * 0.4f) * drv);
            SVF_TICK(f, &v->s[0], x, lo, bp);
            x = lo;
            break;
        case 4:
            x = (saw_bl(pa, d) + saw_bl(pb, db) + saw_bl(pc, d * rc)) * 0.35f;
            SVF_TICK(f, &v->s[0], x, lo, bp);
            x = lo;
            break;
        default:
            x = pulse_bl(pa, d, 0.5f) * 0.5f + tsin(pa);
            SVF_TICK(f, &v->s[0], x, lo, bp);
            x = lo * 0.8f;
            break;
        }
        x += tsin(pb) * sh + nlp * hz * 0.25f + tsin(ps) * sk + tsin(pu) * sub;
        out[i] = x * amp0 * LV[algo];
        amp0 += damp;
        pa += d; if (pa >= 1.0f) pa -= 1.0f;
        pb += db; if (pb >= 1.0f) pb -= 1.0f;
        pm += dm; if (pm >= 1.0f) pm -= 1.0f;
        ps += ds; if (ps >= 1.0f) ps -= 1.0f;
        pu += d * 0.5f; if (pu >= 1.0f) pu -= 1.0f;
        pc += d * (algo == 2 ? 1.4983f : rc); if (pc >= 1.0f) pc -= 1.0f;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pm; v->ph[3] = ps; v->ph[4] = pu; v->ph[5] = pc;
    v->s[2] = nlp; v->s[3] = am;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define NGON 12
#define NRIP 4
#define WCX 168.0f               /* the wheel's hub */
#define WCY 98.0f
#define WR 50.0f
#define HX 118.0f                /* the figure's head */
#define HY 176.0f
static f32 wang, lev_s, egg, gon[NGON], rip[NRIP];
static int rip_i, egg_done, inited;
static uint32_t seen_n;

static f32 hsh(uint32_t n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return (f32)(n & 0xFFFFu) * (1.0f / 65536.0f); }

/* the wildfire on the far ridge: a glow, a dark ridge in strips, flames on its line, a plume */
static APART void fire(f32 qt, f32 lq, f32 rb, f32 hz)
{
    static const f32 RX[7] = {10, 30, 52, 74, 98, 104, 104}, RY[7] = {138, 128, 136, 124, 134, 150, 170};
    f32 q[8], fl;
    int i, nf = 5 + (int)(rb * 4.0f + lq * 3.0f), sn = (int)(qt * 7.0f);
    g_glow(56.0f, 136.0f, 72.0f, 0.4f + 0.3f * lq + 0.2f * hz);
    g_glow(46.0f + 3.0f * (f32)(sn % 5), 86.0f - 4.0f * (f32)(sn % 3), 22.0f + 18.0f * hz, 0.12f + 0.12f * hz);
    for (i = 0; i < nf; i++) {
        fl = (7.0f + 9.0f * rb + 5.0f * hsh((uint32_t)(sn * 9 + i))) * (0.6f + 0.6f * lq);
        q[0] = 14.0f + 14.0f * (f32)i; q[1] = 132.0f - 2.0f * (f32)(i & 1);
        q[2] = q[0] + 7.0f; q[3] = q[1];
        q[4] = q[0] + 3.0f + 3.0f * hsh((uint32_t)(sn + i)); q[5] = q[1] - fl;
        g_fill(q, 3, 0.55f + 0.35f * hsh((uint32_t)(sn * 3 + i)));
    }
    g_mode(G_PAINT);
    for (i = 0; i < 5; i++) {
        q[0] = RX[i]; q[1] = RY[i]; q[2] = RX[i + 1]; q[3] = RY[i + 1];
        q[4] = q[2]; q[5] = 196.0f; q[6] = q[0]; q[7] = 196.0f;
        g_fill(q, 4, 0.0f);
    }
    g_mode(G_MAX);
}

static APART void skyline(f32 qt, f32 spq)
{
    int i;
    g_mode(G_PAINT);
    for (i = 0; i < 12; i++) {
        f32 x = 10.0f + 19.0f * (f32)i, h = 22.0f + 38.0f * hsh((uint32_t)i + 3u);
        g_rect(x, 196.0f - h, 18.0f, h, 0.0f);
    }
    g_mode(G_MAX);
    for (i = 0; i < 28; i++) {
        uint32_t k = (uint32_t)i * 5u + 40u;
        f32 h = 6.0f + 40.0f * hsh(k);
        g_rect(14.0f + 7.5f * (f32)i, 196.0f - h, 1.8f, 1.8f, hsh(k + (uint32_t)(qt * 0.6f) % 3u) > 0.5f ? 0.7f + 0.3f * spq : 0.0f);
    }
}

static APART void wheel(f32 wa, f32 spq, f32 lit)
{
    int i;
    g_line(WCX, WCY, WCX - 28.0f, 190.0f, 2.2f, 0.75f);
    g_line(WCX, WCY, WCX + 28.0f, 190.0f, 2.2f, 0.75f);
    g_ring(WCX, WCY, WR, 1.8f, 0.9f);
    g_ring(WCX, WCY, WR - 9.0f, 1.0f, 0.7f);
    for (i = 0; i < NGON; i++) {
        f32 a = wa + (f32)i * (1.0f / NGON), c = cos_turns(a), s = sin_turns(a);
        g_line(WCX, WCY, WCX + c * WR, WCY + s * WR, 1.2f, 0.75f);
        g_disc(WCX + c * WR, WCY + s * WR + 3.0f, 3.2f, maxf(gon[i], 0.7f + 0.3f * sat(lit + spq)));
    }
    g_disc(WCX, WCY, 4.0f, 1.0f);
}

/* the window: the dark frame and its mullion, the sill, a silhouette leaning out with the fire on its cheek */
static APART void frame(void)
{
    g_mode(G_PAINT);
    g_rect(0.0f, 0.0f, 240.0f, 10.0f, 0.0f);
    g_rect(0.0f, 0.0f, 10.0f, 240.0f, 0.0f);
    g_rect(230.0f, 0.0f, 10.0f, 240.0f, 0.0f);
    g_rect(98.0f, 10.0f, 5.0f, 186.0f, 0.0f);
    g_rect(0.0f, 196.0f, 240.0f, 44.0f, 0.0f);
    g_disc(HX, HY, 12.0f, 0.0f);
    g_ellipse(HX, 202.0f, 28.0f, 16.0f, 0.0f, 0.0f);
    g_mode(G_MAX);
    g_poly((const f32[]){10, 10, 230, 10, 230, 196, 10, 196}, 4, 1, 1.8f, 0.8f);
    g_line(100.5f, 10.0f, 100.5f, 196.0f, 3.0f, 0.3f);
    g_line(0.0f, 196.0f, 240.0f, 196.0f, 1.8f, 0.8f);
    g_ring(HX, HY, 12.5f, 1.4f, 0.85f);
    g_arc(HX, 202.0f, 28.5f, 0.5f, 1.0f, 1.4f, 0.8f);
}

static APART void egg_run(const Vis *vis)
{
    f32 u, qt;
    int i, held = 0;
    for (i = 0; i < NVOICE; i++)
        held += vis->v[i].on && vis->v[i].gate && !vis->v[i].seq;
    if (held < 2)
        egg_done = 0;
    if (held >= 5 && !egg_done && egg <= 0.0f && EGGS_ON) {
        egg_done = 1;
        egg = 1.0f;
        eng_cue(CUE_KOI);
    }
    if (egg <= 0.0f)
        return;
    egg -= vis->dt * 0.14f;
    if (egg <= 0.0f)
        return;
    u = 1.0f - egg;
    qt = (f32)(int)(u * 20.0f) * 0.05f;          /* fireworks: three bursts, one after the other */
    for (i = 0; i < 3; i++) {
        f32 e = qt * 3.0f - (f32)i * 0.8f, cx = 70.0f + 70.0f * (f32)i, cy = 52.0f + 14.0f * (f32)(i & 1);
        int k;
        if (e <= 0.0f || e > 1.0f) continue;
        for (k = 0; k < 10; k++) {
            f32 a = (f32)k * 0.1f + 0.03f * (f32)i, r = 26.0f * ease_out(e);
            g_line(cx + cos_turns(a) * r * 0.5f, cy + sin_turns(a) * r * 0.5f + 6.0f * e * e,
                   cx + cos_turns(a) * r, cy + sin_turns(a) * r + 10.0f * e * e, 1.2f, 0.9f * (1.0f - e));
        }
    }
}

static SMALL void ferris_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i;
    f32 dt = vis->dt, t = vis->t, sp = vis->k[0], bn = vis->k[1], rb = vis->k[2], hz = vis->k[3];
    f32 fade = 0.3f + 0.7f * absf(2.0f * vis->algo_t - 1.0f), lev, lq, spq = (f32)(int)(sp * 5.0f) * 0.2f, hq = (f32)(int)(hz * 6.0f) * (1.0f / 6.0f);
    f32 qt = (f32)(int)(t * 8.0f) * 0.125f, wsp, wa, lit = 0.35f + 0.65f * sat(egg * 4.0f), x, y, ph;
    f32 sky[8] = {10, 10, 230, 10, 230, 150, 10, 150};

    if (vis->fresh || !inited) {
        inited = 1;
        for (i = 0; i < NGON; i++) gon[i] = 0.0f;
        for (i = 0; i < NRIP; i++) rip[i] = 1.0f;
        seen_n = vis->notes;
        lev_s = egg = 0.0f;
    }
    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = sat(lev_s * 2.5f);
    lq = (f32)(int)(lev * 5.0f) * 0.2f;
    if (vis->notes != seen_n) {
        seen_n = vis->notes;
        gon[(int)vis->last_pitch % NGON] = 1.0f;
        rip[rip_i] = 0.0f;
        rip_i = (rip_i + 1) % NRIP;
    }
    for (i = 0; i < NGON; i++) gon[i] = maxf(0.0f, gon[i] - dt * 1.2f);
    wsp = (0.012f + 0.03f * bn + 0.05f * lev) * (algo == 2 ? 0.15f : 1.0f) + egg * 0.6f;
    wang = fractf(wang + wsp * dt);
    wa = (f32)(int)(wang * 192.0f) * (1.0f / 192.0f);
    lit = lit < 0.35f ? 0.35f : lit;

    /* the night: a sky going orange towards the fire, the wheel, the city in front of it, the window */
    g_fillv(sky, 4, 10.0f, 0.04f + 0.04f * hq, 150.0f, 0.2f + 0.12f * hq);
    fire(qt, lq, rb, hq);
    if (algo == 2) {                             /* FREE: still air, banks of haze, stars */
        for (i = 0; i < 6; i++)
            g_disc(130.0f + 90.0f * hsh((uint32_t)i + 9u), 18.0f + 40.0f * hsh((uint32_t)i + 19u), 0.9f,
                   fade * (0.3f + 0.4f * sat(0.5f + 0.5f * sin_turns(qt * 0.3f + hsh((uint32_t)i)))));
        g_glow(150.0f + 10.0f * sin_turns(qt * 0.02f), 160.0f, 50.0f, 0.22f * fade);
    }
    g_origin(algo == 4 ? 2.5f * sin_turns(qt * 0.5f) : 0.0f, 0.0f);   /* NUMB: the wheel wobbles */
    wheel(wa, spq, egg > 0.0f ? 1.0f : 0.0f);
    g_origin(0.0f, 0.0f);
    skyline(qt, spq);

    if (algo == 1) {                             /* ROOFTOP: someone skipping rope on a roof */
        ph = (f32)(int)(fractf(t * (0.6f + 2.5f * bn)) * 12.0f) * (1.0f / 12.0f);
        x = 200.0f;
        y = 176.0f - 5.0f * sat(cos_turns(ph * 2.0f) * 3.0f - 2.0f);
        g_rect(168.0f, 178.0f, 56.0f, 18.0f, 0.0f);
        g_line(168.0f, 178.0f, 224.0f, 178.0f, 1.4f, 0.8f * fade);
        g_line(x, y - 5.0f, x, y - 14.0f, 3.0f, 0.85f * fade);
        g_disc(x, y - 20.0f, 3.2f, 0.85f * fade);
        g_line(x, y, x - 3.0f, y - 7.0f, 1.2f, 0.8f * fade);
        g_line(x, y, x + 3.0f, y - 7.0f, 1.2f, 0.8f * fade);
        g_ellipse(x, y - 11.0f, 14.0f, 14.0f * absf(cos_turns(ph)), 1.0f, 0.7f * fade);
    }
    if (algo == 3) {                             /* EASY: squares march along, and the picture tears */
        int sn = (int)(t * 4.0f);
        for (i = 0; i < 6; i++)
            g_rect(16.0f + (f32)((sn + i * 4) % 22) * 9.0f, 183.0f, 6.0f, 6.0f, (0.5f + 0.4f * sp) * fade);
        if (lq > 0.0f)
            for (i = 0; i < 3; i++)
                g_rect(12.0f + 100.0f * hsh((uint32_t)(sn * 3 + i)), 20.0f + 120.0f * hsh((uint32_t)(sn + i * 17)),
                       20.0f + 80.0f * hsh((uint32_t)(sn * 5 + i)), 2.0f, lq * fade);
    }
    if (algo == 5)                               /* WHATIF: bubbles rise off the bass */
        for (i = 0; i < 6; i++) {
            f32 u = fractf(qt * (0.12f + 0.2f * bn) + (f32)i * 0.17f);
            g_ring(WCX - 40.0f + 16.0f * (f32)i + 5.0f * sin_turns(u * 2.0f + (f32)i * 0.3f), 188.0f - 170.0f * u, 2.5f + 3.0f * u + 3.0f * rb, 1.0f, 0.6f * (1.0f - u) * fade);
        }
    if (algo == 6) {                             /* RUNAWAY: a gondola breaks away along the tangent */
        f32 a = wa + (f32)((int)(qt * (2.0f + 6.0f * bn)) % NGON) * (1.0f / NGON), c = cos_turns(a), s = sin_turns(a);
        g_beam(WCX + c * WR, WCY + s * WR, WCX + c * (WR + 30.0f) - s * 18.0f, WCY + s * (WR + 30.0f) + c * 18.0f, 4.0f, 1.0f, 0.8f * fade, 0.05f, 1.0f);
        g_disc(WCX + c * WR, WCY + s * WR, 4.5f, fade);
    }
    frame();
    if (algo == 7)                               /* RING: rings spread from the window's head */
        for (i = 0; i < NRIP; i++)
            if (rip[i] < 1.0f) {
                g_ring(HX, HY, 14.0f + ease_out(rip[i]) * (50.0f + 30.0f * sp), 1.2f, (1.0f - rip[i]) * 0.6f * fade);
                rip[i] += dt * 1.1f;
            }
    for (i = 0; i < 6; i++) {                    /* embers rise off the ridge */
        f32 u = fractf(qt * 0.1f + hsh((uint32_t)i + 1u));
        g_disc(24.0f + 60.0f * hsh((uint32_t)i + 21u) + 6.0f * sin_turns(u * 2.0f + (f32)i), 130.0f - (50.0f + 60.0f * rb) * u, 1.2f, 0.8f * (1.0f - u));
    }
    egg_run(vis);
}

const InstDef inst_ferris = {
    "FERRIS",
    {255, 150, 50},
    {"SPARK", "BOUNCE", "RUBBER", "HAZE"},
    {"FERRIS", "ROOFTOP", "FREE", "EASY", "NUMB", "WHATIF", "RUNAWAY", "RING"},
    {{50, 50, 50, 30}, 0, {0, 60, 100, 50}, {0, 55, 0, 0}, {22, 5, 46, 55}, {0, 3, 1, 60}, {0, 0, 0}},
    0.3f,
    ferris_block, ferris_note, ferris_render, 0, ferris_draw,
};
