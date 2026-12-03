/* ROMANCE: inspired by "Death & Romance" (Magdalena Bay, Imaginal Disk): a bright pop piano, twinkly synths and a
 * groovy bass. The sound is a two-string FM piano with a tine or glass partial on top and a sub underneath. The
 * picture is the video's set, flat and aquamarine: a bedroom (bed, lamp, a window onto bucolic hills) with a
 * portal ring in its wall. Notes make a being of light stand up in the room and the portal ripple.
 *
 *   K1 BRIGHT  FM index: soft felt to glassy                  the window's sun, the being's rays brighten
 *   K2 TWINKL  the high tine / glass partial                  more rays and stars
 *   K3 GROOVE  a sub bass under every note                    the shadows dance harder
 *   K4 AIR     string chorus width, hammer and breath         the lamp and the being glow wider
 *
 * ROMANCE bright pop piano, PIANO a hammered grand (its keys light), TWINKLE a glass bell at dusk, GROOVE a bass
 * pluck with doppelgangers, BALLAD a soft piano over strings by night, PORTAL a slow shimmering pad with the
 * portal open, UFO a theremin-like glide with a saucer overhead, KISS an electric piano and two figures.
 * (Hidden: five notes down at once, a saucer crosses the room and beams someone up.)
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct RAlgo {
    f32 mr;                      /* modulator ratio */
    f32 i0;                      /* FM index at BRIGHT half way */
    f32 id;                      /* seconds the index takes to fall */
    f32 bd;                      /* seconds the body takes to die */
    f32 det;                     /* second string's detune */
    f32 sr;                      /* the tine's ratio */
    f32 sa;                      /* tine level */
    f32 sd;                      /* seconds the tine takes to die */
    f32 hm;                      /* hammer */
} RAlgo;
static const RAlgo RA[NALGO] = {
    /* ROMANCE */ {1.0f, 2.6f, 0.4f, 2.6f, 0.005f, 14.0f, 0.12f, 0.15f, 0.22f},
    /* PIANO   */ {1.0f, 1.8f, 0.25f, 3.2f, 0.003f, 3.0f, 0.22f, 0.35f, 0.55f},
    /* TWINKLE */ {3.5f, 2.2f, 0.6f, 2.0f, 0.004f, 5.01f, 0.3f, 1.0f, 0.12f},
    /* GROOVE  */ {1.0f, 3.5f, 0.12f, 0.45f, 0.002f, 2.0f, 0.15f, 0.1f, 0.15f},
    /* BALLAD  */ {1.0f, 0.9f, 0.9f, 4.5f, 0.006f, 2.0f, 0.2f, 0.5f, 0.08f},
    /* PORTAL  */ {2.01f, 1.4f, 3.0f, 6.0f, 0.008f, 3.0f, 0.3f, 1.5f, 0.02f},
    /* UFO     */ {1.0f, 0.7f, 5.0f, 30.0f, 0.002f, 2.0f, 0.15f, 1.0f, 0.04f},
    /* KISS    */ {1.0f, 1.2f, 0.5f, 2.8f, 0.006f, 7.0f, 0.16f, 0.2f, 0.15f},
};
static const f32 LV[NALGO] = {0.6f, 0.6f, 0.5f, 0.6f, 0.5f, 0.45f, 0.5f, 0.6f};

static void romance_block(const Blk *b) { (void)b; }

static void romance_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    if (!v->u[0]) v->u[0] = 0x0DA7E5u + v->idx * 6151u;
    if (v->env < 0.001f) {
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        v->s[5] = 0.0f; v->s[6] = 0.0f; v->s[7] = 0.0f; v->s[8] = 0.0f;
    }
    for (i = 0; i < 5; i++) v->s[i] = 1.0f;      /* body, index, tine, sub, hammer: all struck at once */
}

static void romance_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const RAlgo *a = &RA[b->algo];
    int algo = b->algo, i;
    f32 br = b->k[0], tw = b->k[1], gr = b->k[2], air = b->k[3], age = v->age, dt = (f32)n * b->isr;
    f32 pitch = v->pitch + b->bend, d, db, idx, spa, sua, hma, brz, amp, amp0 = v->s[8], damp, kp = 1.0f, padw = 0.0f;
    f32 pa = v->ph[0], pb = v->ph[1], pm = v->ph[2], ps = v->ph[3], pu = v->ph[4], pl = v->s[5], nlp = v->s[6], hit = v->s[4], hk;
    f32 tr = 1.0f;

    if (algo == 3) pitch -= 12.0f;
    if (algo == 5) pitch += 0.12f * tsin(age * 0.8f + v->r1);
    if (algo == 6) pitch += 2.5f * exp2fx(-age * 8.0f) + 0.35f * sat(age * 2.0f) * tsin(age * 5.5f + v->r1);
    d = minf(mtof(pitch) * b->isr, 0.2f);
    db = d * (1.0f + a->det * (0.4f + 2.5f * air));
    idx = a->i0 * (0.15f + 1.7f * br) * VEL_FM(v) * v->s[1];
    if (algo == 5) idx *= 0.6f + 0.4f * tsin(age * 0.6f + v->r2);
    idx = minf(idx, 0.25f / d);
    spa = d * a->sr < 0.4f ? a->sa * tw * 2.0f * v->s[2] : 0.0f;
    sua = gr * 0.9f * v->s[3];
    hma = a->hm * (0.4f + 1.2f * air) * 0.6f;
    brz = air * 0.07f;
    if (algo == 6) tr = 1.0f - 0.25f * (0.5f + 0.5f * tsin(age * 7.0f));
    if (algo == 7) tr = 1.0f - 0.15f * (0.5f + 0.5f * tsin(age * 4.5f + v->r1));
    if (algo == 4) {                             /* the strings under the piano */
        kp = onepole_k(1.0f / (H1_TAU * (500.0f + 3500.0f * br)), b->sr);
        v->s[7] += (1.0f - v->s[7]) * minf(1.0f, dt * 4.0f);
        padw = 0.4f * v->s[7];
    }
    amp = v->s[0] * tr;
    damp = (amp - amp0) / (f32)n;
    hk = 1.0f - b->isr / 0.012f;

    for (i = 0; i < n; i++) {
        f32 m = tsin(pm), x, nz = noise_s(&v->u[0]);
        nlp += (nz - nlp) * 0.35f;
        x = (tsin(pa + idx * m) + tsin(pb + idx * 0.8f * m)) * 0.5f;
        if (algo == 4) {
            pl += ((saw_bl(pa, d) + saw_bl(pb, db)) * 0.5f - pl) * kp;
            x += pl * padw;
        }
        x = x * amp0 + tsin(ps) * spa + tsin(pu + 0.6f * tsin(pu)) * sua + nlp * (hit * hma + brz * amp0);
        out[i] = x * LV[algo];
        amp0 += damp;
        pa += d; if (pa >= 1.0f) pa -= 1.0f;
        pb += db; if (pb >= 1.0f) pb -= 1.0f;
        pm += d * a->mr; if (pm >= 1.0f) pm -= 1.0f;
        ps += d * a->sr; if (ps >= 1.0f) ps -= 1.0f;
        pu += d * 0.5f; if (pu >= 1.0f) pu -= 1.0f;
        hit *= hk;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pm; v->ph[3] = ps; v->ph[4] = pu;
    v->s[5] = pl; v->s[6] = nlp; v->s[4] = hit; v->s[8] = amp;
    v->s[0] *= exp2fx(-dt * 1.4427f / a->bd);
    v->s[1] *= exp2fx(-dt * 1.4427f / a->id);
    v->s[2] *= exp2fx(-dt * 1.4427f / a->sd);
    v->s[3] *= exp2fx(-dt * 1.4427f / (a->bd < 1.0f ? 0.5f : 0.8f * a->bd));
}

/* ---- picture ---------------------------------------------------------------------------- */
#define NRIP 6
#define PCX 58.0f                /* the portal in the wall */
#define PCY 72.0f
#define WX 146.0f                /* the window */
#define WY 34.0f
#define WW 68.0f
#define WH 72.0f
static f32 rip[NRIP], bl, blv, lev_s, ks, egg;
static int rip_i, egg_done, inited;
static uint32_t seen_n;

static f32 hsh(uint32_t n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return (f32)(n & 0xFFFFu) * (1.0f / 65536.0f); }

/* a flat silhouette: feet at y, leaning lean pixels towards the side */
static APART void figure(f32 x, f32 y, f32 h, f32 lean, f32 a)
{
    g_line(x - h * 0.12f, y, x, y - h * 0.45f, h * 0.11f, a);
    g_line(x + h * 0.12f, y, x, y - h * 0.45f, h * 0.11f, a);
    g_line(x, y - h * 0.45f, x + lean * 0.8f, y - h * 0.8f, h * 0.2f, a);
    g_disc(x + lean, y - h * 0.9f, h * 0.1f, a);
}

static APART void saucer(f32 x, f32 y, f32 s, f32 t, f32 a)
{
    int i;
    g_ellipse(x, y, 22.0f * s, 5.0f * s, 0.0f, a);
    g_arc(x, y - 1.0f * s, 9.0f * s, 0.5f, 1.0f, 1.2f, a);
    for (i = -2; i <= 2; i++)
        g_disc(x + (f32)i * 8.0f * s, y + 1.0f * s, 1.2f * s, (0.3f + 0.7f * sat(sin_turns(t * 2.0f + (f32)i * 0.2f) + 0.5f)) * a);
}

/* the window onto bucolic hills: a sun by day, a moon and stars by night */
static APART void window(f32 t, int night, int stars, f32 fade, f32 sun)
{
    int x, i;
    g_rect(WX, WY, WW, WH, night ? 0.05f : 0.12f);
    if (stars)
        for (i = 0; i < 8; i++)
            g_disc(WX + 4.0f + (WW - 8.0f) * hsh((uint32_t)i + 11u), WY + 4.0f + 26.0f * hsh((uint32_t)i + 31u), 0.9f,
                   fade * (0.35f + 0.55f * sat(0.5f + 0.5f * sin_turns(t * 0.3f * (1.0f + hsh((uint32_t)i + 51u)) + hsh((uint32_t)i + 71u)))));
    if (night) {
        g_disc(WX + 50.0f, WY + 16.0f, 6.0f, 0.9f * fade);
        g_mode(G_PAINT);
        g_disc(WX + 53.0f, WY + 14.0f, 5.0f, 0.0f);
        g_mode(G_MAX);
    } else {
        g_glow(WX + 50.0f, WY + 16.0f, 18.0f, (0.25f + 0.3f * sun) * fade);
        g_disc(WX + 50.0f, WY + 16.0f, 6.5f, (0.7f + 0.3f * sun) * fade);
        g_ellipse(WX + 22.0f + 5.0f * sin_turns(t * 0.02f), WY + 24.0f, 9.0f, 3.0f, 0.0f, 0.3f);
        g_ellipse(WX + 36.0f + 4.0f * sin_turns(t * 0.017f + 0.3f), WY + 33.0f, 7.0f, 2.4f, 0.0f, 0.22f);
    }
    for (x = 0; x < 17; x++) {                   /* the hills, in strips four wide */
        f32 u0 = (f32)x * (1.0f / 17.0f), u1 = (f32)(x + 1) * (1.0f / 17.0f), q[8];
        q[0] = WX + u0 * WW; q[2] = WX + u1 * WW; q[4] = q[2]; q[6] = q[0]; q[5] = WY + WH; q[7] = WY + WH;
        q[1] = WY + WH * (0.62f - 0.08f * sin_turns(u0 * 1.1f + 0.2f)); q[3] = WY + WH * (0.62f - 0.08f * sin_turns(u1 * 1.1f + 0.2f));
        g_fill(q, 4, 0.18f);
        q[1] = WY + WH * (0.78f - 0.07f * sin_turns(u0 * 1.7f + 0.6f)); q[3] = WY + WH * (0.78f - 0.07f * sin_turns(u1 * 1.7f + 0.6f));
        g_fill(q, 4, 0.32f);
    }
    g_line(WX + 16.0f, WY + WH - 4.0f, WX + 16.0f, WY + WH - 20.0f, 2.0f, 0.5f);
    g_disc(WX + 16.0f, WY + WH - 26.0f, 8.0f, 0.45f);
    g_rect(WX - 1.0f, WY - 1.0f, WW + 2.0f, 2.0f, 0.6f);
    g_rect(WX - 1.0f, WY + WH - 1.0f, WW + 2.0f, 2.0f, 0.6f);
    g_rect(WX - 1.0f, WY - 1.0f, 2.0f, WH + 2.0f, 0.6f);
    g_rect(WX + WW - 1.0f, WY - 1.0f, 2.0f, WH + 2.0f, 0.6f);
    g_line(WX + WW * 0.5f, WY, WX + WW * 0.5f, WY + WH, 1.4f, 0.5f);
    g_line(WX, WY + WH * 0.4f, WX + WW, WY + WH * 0.4f, 1.4f, 0.5f);
}

/* the bed, the nightstand and its lamp */
static APART void furniture(f32 lamp)
{
    static const f32 SH[] = {183, 138, 207, 138, 202, 120, 188, 120};
    g_rect(14.0f, 120.0f, 8.0f, 58.0f, 0.5f);
    g_rect(22.0f, 150.0f, 76.0f, 28.0f, 0.28f);
    g_rect(46.0f, 146.0f, 52.0f, 32.0f, 0.4f);
    g_line(52.0f, 152.0f, 52.0f, 176.0f, 1.0f, 0.2f);
    g_line(64.0f, 152.0f, 64.0f, 176.0f, 1.0f, 0.2f);
    g_ellipse(36.0f, 146.0f, 12.0f, 5.0f, 0.0f, 0.55f);
    g_rect(176.0f, 152.0f, 38.0f, 26.0f, 0.3f);
    g_poly((const f32[]){176, 152, 214, 152, 214, 178, 176, 178}, 4, 1, 1.2f, 0.5f);
    g_line(195.0f, 152.0f, 195.0f, 138.0f, 2.0f, 0.5f);
    g_fill(SH, 4, 0.45f);
    g_glow(195.0f, 132.0f, 26.0f, lamp);
}

static APART void egg_run(const Vis *vis)
{
    f32 u, x, y, lift;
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
    x = -16.0f + 272.0f * u;
    y = 26.0f + 8.0f * sin_turns(u * 3.0f);
    lift = sat((u - 0.25f) * 1.6f);
    g_beam(x, y + 4.0f, x, 178.0f, 3.0f, 22.0f, 0.4f, 0.05f, 1.0f);
    saucer(x, y, 1.0f, vis->t, 1.0f);
    figure(x, 178.0f - lift * 120.0f, 30.0f, 0.0f, 0.95f);
}

static SMALL void romance_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, night = algo == 4 || algo == 6;
    f32 dt = vis->dt, t = vis->t, br = vis->k[0], tw = vis->k[1], gr = vis->k[2], air = vis->k[3];
    f32 fade = 0.3f + 0.7f * absf(2.0f * vis->algo_t - 1.0f), lev, b, pr = 28.0f, ra;

    if (vis->fresh || !inited) {
        inited = 1;
        for (i = 0; i < NRIP; i++) rip[i] = 1.0f;
        seen_n = vis->notes;
        bl = blv = lev_s = ks = egg = 0.0f;
    }
    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = sat(lev_s * 2.0f);
    if (vis->notes != seen_n) {
        seen_n = vis->notes;
        blv += 2.0f;
        rip[rip_i] = 0.0f;
        rip_i = (rip_i + 1) % NRIP;
    }
    spring_z(&bl, &blv, sat(lev_s * 3.0f), 10.0f, 0.7f, dt);
    b = sat(bl);
    ks += (sat(lev_s * 3.0f) - ks) * minf(1.0f, dt * 2.0f);

    /* the set: back wall, floor, the vanishing lines of the boards */
    g_rect(12.0f, 12.0f, 216.0f, 166.0f, 0.07f);
    g_rect(0.0f, 178.0f, 240.0f, 62.0f, 0.12f);
    g_poly((const f32[]){12, 12, 228, 12, 228, 178, 12, 178}, 4, 1, 1.6f, 0.5f);
    g_line(0.0f, 178.0f, 240.0f, 178.0f, 1.6f, 0.55f);
    for (i = -1; i <= 1; i++)
        g_line(120.0f + (f32)i * 52.0f, 178.0f, 120.0f + (f32)i * 90.0f, 240.0f, 1.0f, 0.12f);
    window(t, night, night || algo == 2, fade, br);
    furniture((0.3f + (night ? 0.2f : 0.0f) + 0.2f * lev + 0.15f * air) * (algo == 4 ? 1.4f : 1.0f));

    /* the portal ring: ripples go out from it with every note */
    if (algo == 5) {
        pr = 34.0f;
        g_glow(PCX, PCY, 34.0f, (0.4f + 0.3f * lev) * fade);
        g_disc(PCX + 6.0f, PCY - 6.0f, 5.0f, 0.9f * fade);                 /* bucolic, through the ring */
        g_line(PCX - 26.0f, PCY + 10.0f, PCX + 26.0f, PCY + 10.0f, 1.2f, 0.6f * fade);
        g_arc(PCX, PCY + 26.0f, 30.0f, 0.6f, 0.9f, 1.4f, 0.5f * fade);
    }
    g_ellipse(PCX, PCY, pr + 1.5f * lev * sin_turns(t * 2.0f), pr, 2.4f, algo == 5 ? 0.9f : 0.45f);
    g_ring(PCX, PCY, pr - 6.0f, 1.0f, 0.18f);
    g_ring(PCX, PCY, pr - 12.0f, 1.0f, 0.18f);
    for (i = 0; i < NRIP; i++)
        if (rip[i] < 1.0f) {
            g_ring(PCX, PCY, pr + ease_out(rip[i]) * (24.0f + 20.0f * br), 1.2f, (1.0f - rip[i]) * (0.4f + 0.4f * lev));
            rip[i] += dt * 0.9f;
        }

    /* variations on the room */
    if (algo == 1) {                             /* PIANO: its keys, lit where a note sounds */
        static const uint8_t W[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
        for (i = 0; i <= 14; i++)
            g_line(20.0f + (f32)i * 14.3f, 196.0f, 20.0f + (f32)i * 14.3f, 236.0f, 1.0f, 0.4f);
        g_line(20.0f, 196.0f, 20.0f + 14.0f * 14.3f, 196.0f, 1.2f, 0.5f);
        g_line(20.0f, 236.0f, 20.0f + 14.0f * 14.3f, 236.0f, 1.2f, 0.5f);
        for (i = 0; i < NVOICE; i++) {
            int nn = (int)vis->v[i].note - 48;
            if (vis->v[i].on && vis->v[i].env > 0.01f && nn >= 0 && nn < 24)
                g_rect(21.0f + (f32)(nn / 12 * 7 + W[nn % 12]) * 14.3f, 197.0f, 12.3f, 38.0f, 0.8f * sat(vis->v[i].env * 2.0f));
        }
    }
    if (algo == 2 || algo == 0)                  /* a little saucer over the hills */
        saucer(WX + 24.0f + 8.0f * sin_turns(t * 0.03f), WY + 12.0f, 0.22f, t, 0.8f * fade);
    if (algo == 6) {                             /* UFO: overhead, its beam down on the room */
        g_beam(120.0f, 42.0f, 120.0f, 178.0f, 8.0f, 40.0f, 0.2f * fade, 0.04f * fade, 1.0f);
        saucer(120.0f, 34.0f + 1.5f * sin_turns(t * 0.3f), 1.0f, t, fade);
    }
    if (algo == 3) {                             /* GROOVE: doppelgangers, dancing in time */
        for (i = -3; i <= 3; i++)
            if (i)
                figure(120.0f + (f32)i * 26.0f, 178.0f - (2.0f + 6.0f * gr) * lev * absf(sin_turns(vis->beat * 0.5f + (f32)i * 0.1f)), 62.0f, 5.0f * (f32)(i & 1 ? 1 : -1) * lev, 0.28f * fade);
    }
    if (algo == 7) {                             /* KISS: two figures meet */
        f32 gap = lerpf(40.0f, 7.0f, ks), ln = gap * 0.9f * ks;
        figure(120.0f - gap, 178.0f, 72.0f, ln, 0.75f * fade);
        figure(120.0f + gap, 178.0f, 72.0f, -ln, 0.75f * fade);
        if (ks > 0.7f)
            g_glow(120.0f, 112.0f, 18.0f, (ks - 0.7f) * 2.0f * fade);
    } else if (b > 0.02f) {                      /* the being of light */
        int nr = 4 + (int)(tw * 8.0f);
        ra = (0.5f + 0.5f * br) * b;
        g_glow(120.0f, 128.0f, 34.0f + 14.0f * b + 14.0f * air, 0.5f * b);
        g_beam(120.0f, 112.0f, 120.0f, 176.0f, 12.0f, 18.0f, ra, ra * 0.6f, 0.8f);
        g_disc(120.0f, 104.0f, 7.0f, b);
        for (i = 0; i < nr; i++) {
            f32 an = (f32)i / (f32)nr + t * 0.05f, c = cos_turns(an), s = sin_turns(an), r0 = 12.0f, r1 = 20.0f + 16.0f * b * (0.5f + br);
            g_line(120.0f + c * r0, 104.0f + s * r0, 120.0f + c * r1, 104.0f + s * r1, 1.0f, 0.7f * ra);
        }
    }
    egg_run(vis);
}

const InstDef inst_romance = {
    "ROMANCE",
    {110, 230, 215},
    {"BRIGHT", "TWINKL", "GROOVE", "AIR"},
    {"ROMANCE", "PIANO", "TWINKLE", "GROOVE", "BALLAD", "PORTAL", "UFO", "KISS"},
    {{50, 50, 50, 30}, 0, {0, 60, 100, 50}, {0, 55, 0, 0}, {22, 5, 46, 55}, {0, 3, 1, 60}, {0, 0, 0}},
    0.3f,
    romance_block, romance_note, romance_render, 0, romance_draw,
};
