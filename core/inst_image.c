/* IMAGE: inspired by "Image" (Magdalena Bay, Imaginal Disk). Disco synth-pop: a funky octave bassline under
 * sparkling 80s polysynth stabs and chords. The picture is the video's mid-90s home-shopping set: a pedestal
 * with a rotating low-poly product, a price tag, a phone strip and sparkle stars, and a star-shaped monster
 * leaning in. The algorithms change scene (waiting room, operating chair with giant scissors).
 *
 *   K1 FUNK    the octave flips and the pump              the object spins faster
 *   K2 GLIMMR  sparkle partials and chorus detune         more sparkles
 *   K3 BUILD   the filter opens (and rises with the note) the monster leans in
 *   K4 SHINE   drive and air                              bigger sparkles
 *
 * IMAGE a lush polysynth, DISCO an octave bass, SPARKLE FM glitter, BASS a low funk bass, STAB a chord stab,
 * SHOP a jingle lead, MONSTER a growling bass-lead, SCISSOR saws with a snip of noise.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[NALGO] = {0.98f, 0.53f, 0.66f, 0.65f, 0.9f, 0.72f, 0.5f, 1.0f, 0.0f};   /* leveled to within 2 dB on a C4 at velocity 100 */
static const uint8_t DIV[8] = {4, 2, 3, 2, 2, 2, 4, 3};      /* the octave flips on step % DIV == PHA */
static const uint8_t PHA[8] = {3, 1, 0, 1, 1, 1, 2, 1};
static const uint8_t RM[8] = {1, 1, 1, 2, 1, 2, 1, 2};       /* steps per eighth note */

static void image_block(const Blk *b) { (void)b; }

static void image_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0x1A9E0D15u + v->idx * 2713u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 14; i++)
            v->s[i] = 0.0f;
        v->ph[0] = 0.0f;
        v->ph[1] = v->r1;
        v->ph[2] = v->r2;
        v->ph[3] = 0.0f;
        v->ph[4] = v->r1;
        v->ph[5] = v->r2;
        v->s[1] = 1.0f;
    }
}

static void image_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i, step;
    f32 fk = b->k[0], gl = b->k[1], bd = b->k[2], sh = b->k[3], age = v->age;
    f32 pitch = v->pitch + b->bend, q = 1.6f, fe, d, det, m1, m2, dd, idx = 0.0f, hi, sp, tgt, g0 = v->s[1], g1, dg;
    f32 pa = v->ph[0], pb = v->ph[1], pc = v->ph[2], po = v->ph[3], ps = v->ph[4], pt = v->ph[5], oc = v->s[0];
    f32 rate = b->bpm * (1.0f / 60.0f) * 2.0f * (f32)RM[algo], ma, mb, drive = 1.0f + sh * 3.0f, rise;
    Svf fa;

    det = 0.004f + 0.012f * gl;
    m1 = 1.0f + det;
    m2 = 1.0f - det;
    switch (algo) {
    case 0: fe = 2.2f + 1.5f * (1.0f - exp2fx(-age * 0.8f)); break;                                              /* IMAGE */
    case 1: fe = 1.5f + 2.5f * exp2fx(-age * 5.0f); break;                                                       /* DISCO */
    case 2:                                                                                                      /* SPARKLE */
        fe = 4.0f; m1 = 3.5f; m2 = 2.0f;
        hi = sat((pitch - 66.0f) * (1.0f / 30.0f));                                                              /* the sidebands of a 3.5 ratio fold over Nyquist up high: */
        idx = (0.5f + sh * 2.5f) * VEL_FM(v) * (0.4f + 0.6f * exp2fx(-age * 1.2f)) * (1.0f - 0.65f * hi);        /* fewer of them, */
        drive = 1.0f + sh * 3.0f * (1.0f - 0.5f * hi);                                                           /* and less drive into the clip */
        break;
    case 3: fe = 1.5f + 2.0f * exp2fx(-age * 6.0f); pitch -= 12.0f; q = 2.4f; m1 = 0.5f; break;                  /* BASS */
    case 4: fe = 1.5f + 3.0f * exp2fx(-age * 9.0f); m1 = 1.2599f * (1.0f + det); m2 = 1.4983f * (1.0f - det); break; /* STAB */
    case 5: fe = 3.5f; pitch += 0.2f * tsin(age * 6.0f) * sat(age * 2.0f); m1 = 2.0f * (1.0f + det); break;      /* SHOP */
    case 6: fe = 1.0f + 1.6f * (0.5f + 0.5f * tsin(age * 3.0f)); pitch -= 12.0f; q = 2.2f; m1 = 0.5f; m2 = 1.01f; break; /* MONSTER */
    default: fe = 3.0f; break;                                                                                   /* SCISSOR */
    }
    rise = bd * 1.5f * (1.0f - exp2fx(-age * 0.6f));
    d = minf(mtof(pitch) * b->isr, 0.3f);
    dd = minf(d * 2.0f, 0.45f);
    ma = d * 4.0f < 0.45f ? 4.0f : 2.0f;
    mb = d * 6.0f < 0.45f ? 6.01f : 3.01f;
    svf_set(&fa, 100.0f * exp2fx(fe + bd * 3.5f + rise + (pitch - 60.0f) * (1.0f / 24.0f)), q + bd * 1.2f, b->isr);

    step = (int)(age * rate);
    sp = age * rate - (f32)step;
    tgt = (step % DIV[algo]) == PHA[algo] ? fk : 0.0f;
    g1 = 1.0f - 0.5f * fk * sp;
    dg = (g1 - g0) * (1.0f / (f32)n);

    for (i = 0; i < n; i++) {
        f32 x, lo, bp, nz = noise_s(&v->u[0]), spark, y;
        oc += (tgt - oc) * 0.02f;
        switch (algo) {
        case 0: x = (saw_bl(pa, d) + saw_bl(pb, d * m1) + saw_bl(pc, d * m2)) * 0.33f; break;
        case 1: x = pulse_bl(pa, d, 0.45f) * 0.7f + saw_bl(pb, d * m1) * 0.3f; break;
        case 2: x = tsin(pa + idx * tsin(pb)) * 0.8f + 0.4f * tsin(pc + idx * 0.3f * tsin(pa)); break;
        case 3: x = saw_bl(pa, d) * 0.7f + tsin(pb) * 0.5f; break;
        case 4: x = (saw_bl(pa, d) + saw_bl(pb, d * m1) + saw_bl(pc, d * m2)) * 0.33f; break;
        case 5: x = pulse_bl(pa, d, 0.3f) * 0.6f + pulse_bl(pb, minf(d * m1, 0.45f), 0.5f) * 0.3f; break;
        case 6: x = softclip((saw_bl(pa, d) * 0.6f + pulse_bl(pb, d * m1, 0.3f) * 0.4f + saw_bl(pc, d * m2) * 0.3f) * (1.5f + sh * 3.0f)); break;
        default: x = (saw_bl(pa, d) + saw_bl(pb, d * m1)) * 0.4f + nz * exp2fx(-sp * 18.0f) * 0.8f; break;
        }
        x += oc * saw_bl(po, dd) * 0.6f;
        if (algo != 6) x = softclip(x * drive) * (1.0f / (0.6f + 0.4f * drive));
        SVF_TICK(fa, &v->s[2], x, lo, bp);
        spark = (tsin(ps) * 0.4f + tsin(pt) * 0.25f) * (0.6f + 0.4f * tsin(age * 7.0f + v->r1));
        y = lo + sh * 0.25f * bp + gl * 0.5f * spark;
        out[i] = y * g0 * LEVEL[algo];
        g0 += dg;
        pa += d; if (pa >= 1.0f) pa -= 1.0f;
        pb += d * m1; pb -= (f32)(int)pb;       /* SPARKLE's m1 = 3.5 can step past 1 at d > 0.286: a single subtract would run away */
        pc += d * m2; if (pc >= 1.0f) pc -= 1.0f;
        po += dd; if (po >= 1.0f) po -= 1.0f;
        ps += d * ma; if (ps >= 1.0f) ps -= 1.0f;
        pt += d * mb; if (pt >= 1.0f) pt -= 1.0f;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pc; v->ph[3] = po; v->ph[4] = ps; v->ph[5] = pt;
    v->s[0] = oc;
    v->s[1] = g1;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define NSPK 8
static struct { f32 x, y, life; } spk[NSPK];
static f32 pop, popv, lean_s, rot, snip, snipv;
static uint32_t sn[NVOICE], seen_n;
static int inited, nspk;

/* step a non-negative value to n levels per unit, so slow motion repaints in jumps */
static f32 qz(f32 x, f32 n) { return (f32)(int)(x * n + 0.5f) / n; }

static APART void sparkle(f32 x, f32 y, f32 r, f32 a)
{
    g_line(x - r, y, x + r, y, 1.2f, a);
    g_line(x, y - r, x, y + r, 1.2f, a);
    g_disc(x, y, r * 0.3f, a);
}

/* a five-point monster: points pulse, eyes look at (lx, ly) */
static APART void monster(f32 cx, f32 cy, f32 ro, f32 rot_, f32 pulse, f32 lx, f32 ly, f32 a)
{
    f32 p[20], ex = clampf((lx - cx) * 0.02f, -1.0f, 1.0f), ey = clampf((ly - cy) * 0.02f, -1.0f, 1.0f);
    int i;
    for (i = 0; i < 10; i++) {
        f32 r = (i & 1) ? ro * 0.48f : ro * (1.0f + pulse * (0.7f + 0.3f * (f32)((i >> 1) & 1)));
        f32 t = rot_ + (f32)i * 0.1f - 0.25f;
        p[i * 2] = cx + r * cos_turns(t);
        p[i * 2 + 1] = cy + r * sin_turns(t);
    }
    g_poly(p, 10, 1, 2.2f, a);
    for (i = -1; i <= 1; i += 2) {
        f32 x = cx + (f32)i * ro * 0.17f;
        g_ring(x, cy - ro * 0.06f, ro * 0.12f, 1.6f, a);
        g_disc(x + ex * ro * 0.04f, cy - ro * 0.06f + ey * ro * 0.04f, ro * 0.05f, a);
    }
    g_arc(cx, cy + ro * 0.08f, ro * 0.2f, 0.1f, 0.4f, 1.6f, a);
}

/* a low-poly product: 0 cube, 1 gem, 2 disco ball */
static APART void object(int kind, f32 cx, f32 cy, f32 r, f32 ry, f32 a)
{
    f32 X[8], Y[8], c = cos_turns(ry), s = sin_turns(ry);
    int i, j, nv = kind == 0 ? 8 : 6;
    if (kind == 2) {
        g_ring(cx, cy, r, 1.4f, a);
        for (i = 0; i < 3; i++) g_ellipse(cx, cy, r * absf(cos_turns(ry + (f32)i * (1.0f / 6.0f))), r, 1.0f, a * 0.8f);
        g_line(cx - r, cy, cx + r, cy, 1.0f, a * 0.8f);
        g_line(cx - r * 0.8f, cy - r * 0.5f, cx + r * 0.8f, cy - r * 0.5f, 1.0f, a * 0.8f);
        g_line(cx - r * 0.8f, cy + r * 0.5f, cx + r * 0.8f, cy + r * 0.5f, 1.0f, a * 0.8f);
        return;
    }
    for (i = 0; i < nv; i++) {
        f32 x, y, z;
        if (kind == 0) { x = (i & 1) ? 1.0f : -1.0f; y = (i & 2) ? 1.0f : -1.0f; z = (i & 4) ? 1.0f : -1.0f; x *= 0.8f; y *= 0.8f; z *= 0.8f; }
        else { x = i < 2 ? (i ? 1.0f : -1.0f) : 0.0f; y = (i >> 1) == 1 ? (i & 1 ? 1.3f : -1.3f) : 0.0f; z = i > 3 ? (i & 1 ? 1.0f : -1.0f) : 0.0f; }
        X[i] = cx + r * (x * c + z * s);
        Y[i] = cy + r * (y * 0.93f - (-x * s + z * c) * 0.37f);
    }
    for (i = 0; i < nv; i++)
        for (j = i + 1; j < nv; j++)
            if (kind == 0 ? (((i ^ j) & ((i ^ j) - 1)) == 0) : ((i >> 1) != (j >> 1)))
                g_line(X[i], Y[i], X[j], Y[j], 1.6f, a);
}

static APART void chair(f32 x, f32 y, f32 a)
{
    g_rect(x, y, 30.0f, 4.0f, a);
    g_line(x + 2.0f, y, x + 2.0f, y - 26.0f, 2.5f, a);
    g_line(x + 3.0f, y + 4.0f, x + 1.0f, y + 22.0f, 1.6f, a);
    g_line(x + 27.0f, y + 4.0f, x + 29.0f, y + 22.0f, 1.6f, a);
}

/* the battery: the channel's "stock left" bar, top right in every scene; on USB it is being restocked */
static APART void stock(const Vis *vis, f32 fade)
{
    f32 q, k;
    int i, at;
    if (vis->batt < 0.0f) return;
    q = 0.125f * (f32)ifloor(vis->batt * 48.0f + 0.5f);          /* blocks, in eighths (6: full) */
    k = fade * 0.25f * (f32)ifloor(4.0f * batt_blink(vis) + 0.5f);
    at = vis->batt_usb ? (int)(vis->t * 6.0f) % 6 : -1;
    g_mode(G_PAINT);
    g_rect(142.0f, 4.0f, 94.0f, 17.0f, 0.0f);
    g_mode(G_MAX);
    g_text(146.0f, 8.0f, "STOCK", 8.0f, 1.2f, 0.7f * fade, 0);
    g_poly((const f32[]){184, 6, 232, 6, 232, 18, 184, 18}, 4, 1, 1.0f, 0.6f * fade);
    for (i = 0; i < 6; i++) {
        f32 x = 187.0f + 7.5f * (f32)i, f = sat(q - (f32)i);
        if (f > 0.0f) g_rect(x, 9.0f, 5.5f * f, 6.0f, 0.95f * k);
        if (i == at) {                           /* over a full block it shows as a gap, over an empty one lit */
            g_mode(G_PAINT);
            g_rect(x, 9.0f, 5.5f, 6.0f, f > 0.5f ? 0.3f * fade : fade);
            g_mode(G_MAX);
        }
    }
}

static SMALL void image_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, shop;
    f32 dt = vis->dt, t = vis->t, fk = vis->k[0], gl = vis->k[1], bd = vis->k[2], sh = vis->k[3];
    f32 fade = 0.3f + 0.7f * qz(absf(2.0f * vis->algo_t - 1.0f), 3.0f), lean, mx, my, mr, ly = 112.0f;
    uint32_t *r = vis->rng;
    f32 rq, pq;

    if (vis->fresh || !inited) { inited = 1; seen_n = vis->notes; }
    if (vis->notes != seen_n) { seen_n = vis->notes; popv += 2.2f; snipv += 4.0f; }
    spring_z(&pop, &popv, 0.0f, 18.0f, 0.3f, dt);
    spring_z(&snip, &snipv, 0.0f, 22.0f, 0.35f, dt);
    lean_s += ((0.2f + 0.8f * bd) - lean_s) * minf(1.0f, dt * 3.0f);
    rot += dt * (0.08f + 0.5f * fk);
    if (rot > 1000.0f) rot = 0.0f;
    lean = qz(lean_s, 6.0f);
    rq = qz(rot, 14.0f);
    pq = qz(pop, 3.0f);
    shop = algo != 3 && algo != 6 && algo != 7;

    /* the set: static, so it costs the panel link nothing */
    if (shop) {
        f32 w[8] = {24.0f, 24.0f, 216.0f, 24.0f, 216.0f, 176.0f, 24.0f, 176.0f};
        g_poly(w, 4, 1, 1.2f, 0.3f * fade);
        for (i = 0; i < 5; i++) g_line(120.0f + (f32)(i - 2) * 12.0f, 176.0f, 120.0f + (f32)(i - 2) * 60.0f, 214.0f, 1.0f, 0.18f * fade);
        g_rect(84.0f, 150.0f, 72.0f, 26.0f, 0.18f * fade);
        g_ellipse(120.0f, 150.0f, 36.0f, 7.0f, 1.4f, 0.6f * fade);
        g_text(30.0f, 30.0f, "LIVE", 8.0f, 1.2f, 0.5f * fade, 0);
        g_rect(24.0f, 184.0f, 74.0f, 22.0f, 0.12f * fade);
        g_text(61.0f, 189.0f, algo == 2 ? "NEW!" : algo == 5 ? "9.99" : "19.99", 12.0f, 1.5f, 0.85f * fade, 1);
        g_rect(24.0f, 212.0f, 192.0f, 14.0f, 0.12f * fade);
        g_text(120.0f, 214.0f, "CALL 555 0199", 9.0f, 1.3f, (vis->beat < 0.5f ? 0.9f : 0.5f) * fade, 1);
        object(algo == 1 ? 2 : algo == 2 ? 1 : 0, 120.0f, 112.0f, 24.0f + 3.0f * pq, rq, 0.9f * fade);
        g_disc(48.0f, 33.0f, 2.5f, (vis->beat < 0.5f ? 0.9f : 0.1f) * fade);
        if (algo == 1) {                         /* a dance floor, one tile lit per note */
            for (i = 0; i < 8; i++) g_rect(30.0f + (f32)i * 22.0f, 178.0f, 18.0f, 4.0f, (i == (int)(vis->notes & 7u) ? 0.9f : 0.15f) * fade);
        }
        if (algo == 4) {                         /* a starburst badge */
            f32 p[24];
            int k;
            for (k = 0; k < 12; k++) {
                f32 rr = (k & 1) ? 14.0f : 22.0f + 4.0f * pq, a2 = (f32)k * (1.0f / 12.0f);
                p[k * 2] = 180.0f + rr * cos_turns(a2);
                p[k * 2 + 1] = 66.0f + rr * sin_turns(a2);
            }
            g_poly(p, 12, 1, 1.6f, 0.8f * fade);
            g_text(180.0f, 62.0f, "NOW", 8.0f, 1.3f, 0.9f * fade, 1);
        }
        mx = 262.0f - 70.0f * lean; my = 118.0f; mr = 36.0f;
        monster(mx, my, mr, 0.004f * (f32)(int)(5.0f * tsin(t * 0.3f)), 0.5f * pq, 120.0f, ly, 0.85f * fade);
    } else if (algo == 3) {                      /* the waiting room */
        for (i = 0; i < 4; i++) chair(24.0f + (f32)i * 50.0f, 170.0f, 0.5f * fade);
        g_line(0.0f, 192.0f, 240.0f, 192.0f, 1.3f, 0.35f * fade);
        g_ring(120.0f, 56.0f, 24.0f, 1.8f, 0.6f * fade);
        g_line(120.0f, 56.0f, 120.0f + 15.0f * cos_turns(rq * 0.2f - 0.25f), 56.0f + 15.0f * sin_turns(rq * 0.2f - 0.25f), 1.8f, 0.9f * fade);
        g_line(120.0f, 56.0f, 120.0f, 40.0f, 1.8f, 0.5f * fade);
        monster(150.0f + 30.0f * lean, 126.0f, 30.0f, 0.0f, 0.7f * pq, 120.0f, 170.0f, 0.85f * fade);
        g_ring(150.0f + 30.0f * lean, 126.0f, 40.0f + 40.0f * pq, 1.2f, 0.4f * pq * fade);
    } else if (algo == 6) {                      /* the monster, close */
        monster(120.0f, 122.0f, 52.0f + 40.0f * lean, 0.004f * (f32)(int)(5.0f * tsin(t * 0.4f)), 0.4f * pq + 0.1f, 120.0f, 120.0f, 0.9f * fade);
    } else {                                     /* the operating chair under a lamp, giant scissors */
        f32 tri[6] = {120.0f, 12.0f, 60.0f, 190.0f, 180.0f, 190.0f}, o = 0.03f + 0.07f * qz(snip, 3.0f) + 0.02f * fk, a2 = -0.3f;
        g_fill(tri, 3, 0.07f * fade);
        g_ellipse(120.0f, 10.0f, 22.0f, 8.0f, 1.6f, 0.7f * fade);
        g_line(120.0f, 0.0f, 120.0f, 4.0f, 1.4f, 0.5f * fade);
        g_rect(76.0f, 150.0f, 88.0f, 8.0f, 0.5f * fade);
        g_rect(150.0f, 100.0f, 8.0f, 50.0f, 0.4f * fade);
        g_line(120.0f, 158.0f, 120.0f, 190.0f, 3.0f, 0.4f * fade);
        g_line(92.0f, 192.0f, 148.0f, 192.0f, 2.0f, 0.4f * fade);
        for (i = -1; i <= 1; i += 2) {
            f32 an = a2 + (f32)i * o;
            f32 dx = cos_turns(an), dy = sin_turns(an);
            g_line(60.0f - 40.0f * dx, 100.0f - 40.0f * dy, 60.0f + 70.0f * dx, 100.0f + 70.0f * dy, 3.0f, 0.9f * fade);
            g_ring(60.0f - 50.0f * dx, 100.0f - 50.0f * dy, 10.0f, 2.0f, 0.8f * fade);
        }
        monster(190.0f - 20.0f * lean, 70.0f, 24.0f, 0.0f, 0.5f * pq, 120.0f, 100.0f, 0.7f * fade);
    }

    /* sparkles: a burst for every note, and an ambient glitter */
    for (i = 0; i < NVOICE; i++) {
        const VVoice *v = &vis->v[i];
        if (v->serial != sn[i]) {
            int k, nk = 1 + (int)(gl * 2.99f);
            sn[i] = v->serial;
            for (k = 0; k < nk; k++) {
                spk[nspk % NSPK].x = 120.0f + rng_s(r) * 60.0f;
                spk[nspk % NSPK].y = 112.0f + rng_s(r) * 50.0f;
                spk[nspk % NSPK].life = 1.0f;
                nspk++;
            }
        }
    }
    for (i = 0; i < NSPK; i++) {
        f32 lf = spk[i].life, l = qz(lf, 3.0f);
        if (l <= 0.0f) continue;
        spk[i].life = lf - dt * 1.6f;
        sparkle(spk[i].x, spk[i].y, (2.0f + 7.0f * sin_turns(l * 0.5f)) * (0.6f + sh * 0.8f), l * fade);
    }
    for (i = 0; i < (int)(gl * 6.99f); i++) {
        f32 a = qz(sat(tsin(t * 0.7f + (f32)i * 0.37f) * 1.5f), 3.0f);
        if (a > 0.05f) sparkle(40.0f + 27.0f * (f32)i + 8.0f * (f32)(i & 1), 60.0f + 38.0f * (f32)((i * 5) % 3), (2.0f + 5.0f * sh) * a, 0.7f * a * fade);
    }
    stock(vis, fade);
}

const InstDef inst_image = {
    "TELESHOP",
    {255, 110, 200},
    {"FUNK", "GLIMMR", "BUILD", "SHINE"},
    {"GLOSS", "DISCO", "SPARKLE", "BASS", "STAB", "SHOP", "MONSTER", "SCISSOR"},
    {{50, 50, 45, 5}, 0, {0, 50, 100, 40}, {0, 55, 0, 0}, {0, 3, 12, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.319f,
    image_block, image_note, image_render, 0, image_draw,
};
