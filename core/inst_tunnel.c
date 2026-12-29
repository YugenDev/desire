/* TUNNEL: inspired by "Tunnel Vision" (Magdalena Bay, Imaginal Disk). A driving, building prog synth-pop line:
 * a sequenced saw-synth arpeggio pulsing at the tempo through a filter that keeps opening, over a sub bass.
 * The picture is a Windows-95-screensaver tunnel of wire rings flying at a light at the end, the edges
 * closing into an iris, with a blocky countdown ("Image" counts down the minutes into it).
 *
 *   K1 SPEED  the arpeggio's rate (half to double the sixteenths)     the rings fly faster
 *   K2 FOCUS  resonance, and the supersaw pulled into one line         the iris closes in
 *   K3 SWEEP  how far the filter opens                                 the rings twist
 *   K4 GLOW   drive and sub bass                                       the light at the end swells
 *
 * TUNNEL a saw pair up the octave, VISION pulse-width eyes, PULSE a short gated pulse, RUSH a supersaw at
 * double time, COUNT a falling FM bell count, WARP an FM dive on every step, IRIS hard-synced saw,
 * LIGHT a wide soft supersaw that hardly gates.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[NALGO] = {0.53f, 0.43f, 0.56f, 0.51f, 0.63f, 0.55f, 0.49f, 0.47f, 0.0f};      /* leveled to within 2 dB on a C4 at velocity 100 */
static const f32 FLOOR[NALGO] = {0.35f, 0.4f, 0.0f, 0.5f, 0.2f, 0.3f, 0.5f, 0.8f};       /* what the pluck leaves between steps */
static const f32 RATE[NALGO] = {1.0f, 1.0f, 1.0f, 2.0f, 0.5f, 1.0f, 1.0f, 0.5f};         /* steps against the sixteenths */
static const int8_t PAT[NALGO][8] = {                                                     /* semitones above the note, per step */
    {0, 12, 0, 12, 7, 12, 0, 12}, {0, 7, 12, 7, 0, 7, 15, 7}, {0, 0, 12, 0, 0, 0, 12, 7}, {0, 12, 7, 12, 0, 12, 10, 12},
    {12, 7, 3, 0, 12, 7, 3, 0}, {0, 7, 0, 12, 0, 7, 0, 15}, {0, 5, 7, 12, 0, 5, 7, 10}, {0, 7, 12, 16, 12, 7, 0, 7},
};

static void tunnel_block(const Blk *b) { (void)b; }

static void tunnel_note(Voice *v, const Blk *b)
{
    (void)b;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 14; i++)
            v->s[i] = 0.0f;
        for (i = 0; i < 6; i++)
            v->ph[i] = 0.0f;
        v->ph[1] = 0.37f * v->r1;
        v->ph[2] = 0.61f * v->r2;
        v->s[5] = 1.0f;                          /* the first step plucks at once */
    }
}

static void tunnel_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i, st_i = (int)v->s[4] & 7;
    f32 sp = b->k[0], fo = b->k[1], sw = b->k[2], gl = b->k[3], age = v->age;
    f32 hz = b->bpm * (1.0f / 15.0f) * exp2fx(sp * 2.0f - 1.0f) * RATE[algo];     /* steps a second */
    f32 rate = hz * b->isr, dk = exp2fx(-1.442695f * b->isr * hz * 1.8f), pk = v->s[5], fl = FLOOR[algo];
    f32 open = 1.0f - exp2fx(-age * (0.5f + 2.0f * sw)), q = 0.8f + 3.2f * fo, drive = 1.0f + 3.5f * gl;
    f32 det = (1.0f - 0.85f * fo) * 0.012f, nrm = LEVEL[algo], sub = 0.1f + 0.45f * gl;
    f32 pa = v->ph[0], pb = v->ph[1], pc = v->ph[2], ps = v->ph[3], pu = v->ph[4], px = v->ph[5];
    f32 pg = v->s[6], jh = v->s[7], pgk = onepole_k(0.001f, b->sr);       /* the pluck's gate, ramped over a millisecond; IRIS's sync jump */
    f32 base = v->pitch + b->bend, d, d1, d2, ds, x, lo, bp, fc, y;
    Svf f;

    d = minf(mtof(base + (f32)PAT[algo][st_i]) * b->isr, 0.3f);
    for (i = 0; i < n; i++) {
        if (i == 0 || ps >= 1.0f) {
            if (ps >= 1.0f) {
                ps -= 1.0f;
                st_i = (st_i + 1) & 7;
                pk = 1.0f;
                d = minf(mtof(base + (f32)PAT[algo][st_i]) * b->isr, 0.3f);
            }
            d1 = d * (1.0f + det);
            d2 = d * (1.0f - det * 1.3f);
            ds = mtof(base - 12.0f) * b->isr;
            fc = 140.0f * exp2fx(1.2f + (2.5f + 5.0f * sw) * open + 1.5f * pk * (0.3f + sw) + (base - 48.0f) * (1.0f / 24.0f));
            svf_set(&f, fc, q, b->isr);
        }
        d1 = d * (1.0f + det);
        d2 = d * (1.0f - det * 1.3f);
        ds = mtof(base - 12.0f) * b->isr;
        switch (algo) {
        case 0: x = (saw_bl(pa, d) + saw_bl(pb, d1)) * 0.5f; break;
        case 1: x = pulse_bl(pa, d, 0.5f - 0.35f * tsin(age * 1.3f + v->r1) * (0.4f + 0.6f * fo)) * 0.7f + 0.4f * saw_bl(pb, d1); break;
        case 2: x = pulse_bl(pa, d, 0.25f) * 0.8f + 0.3f * saw_bl(pb, d1); break;
        case 3: x = (saw_bl(pa, d) + saw_bl(pb, d1) + saw_bl(pc, d2)) * 0.4f; break;
        case 4: x = tsin(pa + (0.4f + 1.6f * pk) * (0.5f + sw) * tsin(pb)) * 0.9f; break;
        case 5: x = tsin(pa + (0.3f + 2.0f * sw) * pk * tsin(pb)) * 0.6f + 0.4f * saw_bl(pc, d); break;
        case 6: {                                /* the sync reset is a step too: band-limit it with the master's blep */
            f32 jc = pa > 1.0f - d ? -pu * blep(pa, d) : pa < d ? jh * blep(pa, d) : 0.0f;
            x = (saw_bl(pu, minf(d * (1.5f + 3.0f * open), 0.45f)) + jc) * 0.8f + 0.2f * saw_bl(pa, d);
            break;
        }
        default: x = (saw_bl(pa, d) + saw_bl(pb, d1) + saw_bl(pc, d2)) * 0.33f + 0.25f * tsin(pu); break;
        }
        x = softclip(x * drive);
        SVF_TICK(f, &v->s[0], x, lo, bp);
        pg += (pk - pg) * pgk;
        y = lo * (fl + (1.0f - fl) * pg);
        out[i] = (y * (1.0f / (0.5f + 0.5f * drive)) + sub * tsin(px)) * nrm * (1.0f + 0.4f * sw * open);
        pk *= dk;
        ps += rate;
        pa += d; if (pa >= 1.0f) { pa -= 1.0f; if (algo == 6) { jh = -pu; pu = 0.0f; } }
        pb += algo == 4 ? d * 2.0f : algo == 5 ? d * 2.0f : d1; if (pb >= 1.0f) pb -= 1.0f;
        pc += algo == 5 ? d : d2; if (pc >= 1.0f) pc -= 1.0f;
        pu += algo == 6 ? d * (1.5f + 3.0f * open) : d * 2.0f; if (pu >= 1.0f) pu -= 1.0f;
        px += ds; if (px >= 1.0f) px -= 1.0f;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pc; v->ph[3] = ps; v->ph[4] = pu; v->ph[5] = px;
    v->s[4] = (f32)st_i;
    v->s[5] = pk;
    v->s[6] = pg;
    v->s[7] = jh;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define NRING 5
static f32 iris_q, zph, zq, kick, kickv, lev_s, iris;
static uint32_t seen_n;
static int inited;

static const uint8_t SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};   /* a seven-segment digit */

/* a blocky countdown digit, x,y its top-left, s the width */
static APART void digit(int n, f32 x, f32 y, f32 s, f32 a)
{
    f32 t = s * 0.2f, h = s * 1.7f, m = h * 0.5f;
    uint8_t g = SEG[n % 10];
    if (g & 1) g_rect(x + t, y, s - t * 2.0f, t, a);
    if (g & 2) g_rect(x + s - t, y + t, t, m - t, a);
    if (g & 4) g_rect(x + s - t, y + m, t, m - t, a);
    if (g & 8) g_rect(x + t, y + h - t, s - t * 2.0f, t, a);
    if (g & 16) g_rect(x, y + m, t, m - t, a);
    if (g & 32) g_rect(x, y + t, t, m - t, a);
    if (g & 64) g_rect(x + t, y + m - t * 0.5f, s - t * 2.0f, t, a);
}

/* one ring of the tunnel: sides 0 a circle, else a polygon (star: every other point pulled in) */
static APART void ring(f32 r, int sides, int star, f32 rot, f32 w, f32 a)
{
    f32 p[24];
    int i, np = star ? sides * 2 : sides;
    if (a < 0.02f || r < 1.5f) return;
    if (!sides) { g_ring(120.0f, 120.0f, r, w, a); return; }
    for (i = 0; i < np; i++) {
        f32 t = rot + (f32)i / (f32)np, rr = star && (i & 1) ? r * 0.55f : r;
        p[i * 2] = 120.0f + rr * cos_turns(t);
        p[i * 2 + 1] = 120.0f + rr * sin_turns(t);
    }
    g_poly(p, np, 1, w, a);
}

/* the battery: a segment of ring held still at the top of the tunnel; on USB a charge runs round it */
static APART void cell_ring(const Vis *vis, f32 fade)
{
    f32 q, k;
    int i, at;
    if (vis->batt < 0.0f) return;
    q = 0.125f * (f32)ifloor(vis->batt * 64.0f + 0.5f);          /* segments, in eighths (8: full) */
    k = fade * 0.25f * (f32)ifloor(4.0f * batt_blink(vis) + 0.5f);
    at = vis->batt_usb ? (int)(vis->t * 8.0f) % 8 : -1;
    g_mode(G_PAINT);
    g_arc(120.0f, 120.0f, 112.0f, 0.655f, 0.845f, 11.0f, 0.0f);   /* dark behind it, over the flying rings */
    g_mode(G_MAX);
    for (i = 0; i < 8; i++) {
        f32 a = 0.67f + 0.02f * (f32)i, f = sat(q - (f32)i);
        g_arc(120.0f, 120.0f, 112.0f, a, a + 0.015f, 6.0f, 0.18f * fade);
        if (f > 0.0f) g_arc(120.0f, 120.0f, 112.0f, a, a + 0.015f * f, 6.0f, k);
        if (i == at) g_arc(120.0f, 120.0f, 105.0f, a, a + 0.015f, 2.5f, fade);
    }
}

static SMALL void tunnel_draw(const Vis *vis)
{
    static const uint8_t SIDES[NALGO] = {4, 0, 4, 5, 4, 6, 7, 6}, STAR[NALGO] = {0, 0, 0, 1, 0, 0, 0, 0};
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, sides = SIDES[algo];
    f32 dt = vis->dt, t = vis->t, sp = vis->k[0], fo = vis->k[1], sw = vis->k[2], gl = vis->k[3];
    f32 fade = 0.3f + 0.7f * absf(2.0f * vis->algo_t - 1.0f), lev, ir, tw, spd, la;

    fade = 0.25f * (f32)(int)(fade * 4.0f + 0.5f);                /* (coarse: a fade redraws every ring) */

    if (vis->fresh || !inited) { inited = 1; seen_n = vis->notes; zph = zq = 0.0f; }
    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 6.0f);
    lev = sat(lev_s * 2.0f);
    if (vis->notes != seen_n) { seen_n = vis->notes; kickv += 1.6f; }
    spring_z(&kick, &kickv, 0.0f, 14.0f, 0.4f, dt);
    spd = (0.1f + 0.3f * sp + 0.12f * lev + 0.15f * maxf(kick, 0.0f)) * (algo == 3 ? 2.2f : algo == 7 ? 0.6f : 1.0f);
    zph += spd * dt;
    if (zph >= 1.0f) { zph -= 1.0f; zq -= 1.0f; }
    if (zph - zq > 0.08f) zq = zph;   /* the rings step along: a still frame costs the panel nothing */
    /* the iris closes with FOCUS and with the notes, and eases back */
    ir = 168.0f - 100.0f * fo - 28.0f * lev - 14.0f * maxf(kick, 0.0f);
    if (algo == 6) ir *= 0.62f;
    if (algo == 7) ir += 50.0f;
    iris += (ir - iris) * minf(1.0f, dt * 7.0f);
    iris_q = 8.0f * (f32)(int)(iris * 0.125f);                  /* (in steps: a still iris costs nothing) */
    tw = (algo == 5 ? 0.5f : 0.06f) * (0.2f + sw * (algo == 5 ? 1.4f : 1.0f)) + (algo == 6 ? 0.08f : 0.0f);

    /* the light at the end: a glow that swells, with a hot core */
    la = (0.35f + 0.5f * (f32)(int)(gl * 6.0f) * (1.0f / 6.0f)) * fade;   /* (still: a moving glow redraws all its dither) */
    g_glow(120.0f, 120.0f, 16.0f + 5.0f * (f32)(int)(gl * 7.0f) + (algo == 7 ? 20.0f : 0.0f), la);
    g_disc(120.0f, 120.0f, 3.0f + 5.0f * gl, minf(1.0f, la + 0.3f));
    if (algo == 1) { g_ellipse(120.0f, 120.0f, 14.0f, 7.0f, 1.2f, 0.7f * fade); g_disc(120.0f, 120.0f, 3.5f, 1.0f); }

    /* the wire between the rings: a line from the light to every corner */
    if (sides && algo != 5) {
        f32 spin = algo == 6 ? t * 0.03f : 0.0f;
        for (i = 0; i < sides; i++) {
            f32 a = spin + (f32)i / (f32)sides, ca = cos_turns(a), sa = sin_turns(a);
            g_line(120.0f + 8.0f * ca, 120.0f + 8.0f * sa, 120.0f + iris_q * 0.8f * ca, 120.0f + iris_q * 0.8f * sa, 1.0f, 0.22f * fade);
        }
    }
    /* the rings, flying out of the dark toward us; the iris fades the ones that reach the edge */
    for (i = 0; i < NRING; i++) {
        f32 z = fractf(zq + (f32)i * (1.0f / (f32)NRING)), r = 4.0f + 190.0f * z * z;
        f32 a = (0.2f + 0.8f * z) * sat(z * 7.0f) * (1.0f - smooth01((r - 0.5f * iris_q) / (0.5f * iris_q + 1.0f)));
        f32 rot = tw * (1.0f - z) * 6.0f + (algo == 5 ? t * 0.04f : 0.0f);
        if (algo == 2) r *= 1.0f + 0.12f * vis->beat * (1.0f - vis->beat);
        ring(r, sides, STAR[algo], rot + (sides == 4 ? 0.125f : 0.0f), 1.0f + 0.5f * z, a * fade);
    }
    /* the iris itself: a dim edge where the dark begins */
    g_ring(120.0f, 120.0f, iris_q, 1.6f, 0.3f * fade);

    /* the countdown: a note takes one off */
    {
        int n = 9 - (int)(vis->notes % 10u);
        f32 big = algo == 4 ? 1.0f : 0.0f, s = 14.0f + 26.0f * big, y = algo == 4 ? 120.0f - s * 0.85f : 202.0f;
        digit(n, 120.0f - s * 0.5f, y, s, (0.35f + 0.5f * maxf(kick, 0.0f) + 0.2f * big) * fade);
    }
    cell_ring(vis, fade);
}

const InstDef inst_tunnel = {
    "WORMHOLE",
    {80, 200, 255},
    {"SPEED", "FOCUS", "SWEEP", "GLOW"},
    {"VORTEX", "FOCUS", "PULSE", "RUSH", "COUNT", "WARP", "IRIS", "LIGHT"},
    {{50, 40, 50, 50}, 0, {10, 60, 80, 50}, {0, 55, 0, 0}, {20, 4, 45, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.424f,
    tunnel_block, tunnel_note, tunnel_render, 0, tunnel_draw,
};
