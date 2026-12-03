/* DISK: inspired by "Feeling DiskInserted?" (Magdalena Bay, Imaginal Disk). The cover's demon hand slides a
 * spinning CD into a forehead; True's upgrade, rejected by her body; imaginal discs, metamorphosis. Glassy FM
 * bells and startup chords, drive clicks and whirr, CD skips, upgrade sweeps. All synthesized.
 *
 *   K1 GLITCH  skip gate and sample crush              ghost disks, jitter, cracks
 *   K2 SPIN    vibrato and whirr, the seek rate        the disk spins faster
 *   K3 SHINE   the FM index: glassier                  the disk's highlight and the slot's glow
 *   K4 MORPH   modulator ratio and the pitch sweep     the hand, data rings, wings grow
 *
 * DISK a glass bell, INSERT a click and a slide in, BOOT a startup chord, SKIP a bell the player stutters,
 * SEEK a drive's clicks and whirr, UPGRADE a morphing rise, REJECT a sour cluster that drops, IMAGINL a
 * pad that flutters its wings. Picture: a head in profile, a clawed hand slides a CD into its forehead
 * while a progress bar loads; each note is one insertion.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct { f32 ratio, dr, idx, dec, sw, swr, clk, lvl; } Alg;
static const Alg AL[8] = {
    {3.5f, 1.5f, 2.2f, 1.6f, 0.0f, 0.0f, 0.15f, 0.55f},    /* DISK */
    {2.0f, 1.0f, 1.6f, 2.0f, -12.0f, 9.0f, 0.7f, 0.6f},    /* INSERT */
    {1.0f, 1.0f, 1.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.4f},      /* BOOT */
    {4.0f, 2.0f, 2.5f, 3.0f, 0.0f, 0.0f, 0.2f, 0.6f},      /* SKIP */
    {1.0f, 2.0f, 1.2f, 6.0f, 0.0f, 0.0f, 1.0f, 0.55f},     /* SEEK */
    {1.5f, 3.0f, 1.8f, 0.7f, -12.0f, 1.4f, 0.1f, 0.5f},    /* UPGRADE */
    {1.414f, 0.7f, 3.0f, 1.0f, 5.0f, 2.5f, 0.3f, 0.45f},   /* REJECT */
    {2.0f, 2.0f, 1.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.5f},      /* IMAGINL */
};

static void disk_block(const Blk *b) { (void)b; }

static void disk_note(Voice *v, const Blk *b)
{
    if (!v->u[0]) v->u[0] = 0xD15C0001u + v->idx * 2719u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 14; i++)
            v->s[i] = 0.0f;
        for (i = 0; i < 6; i++)
            v->ph[i] = 0.0f;
        v->ph[2] = v->r1;
        v->s[10] = v->r2;
        v->s[7] = 1.0f;
    }
    v->s[6] = AL[b->algo & 7].clk;                       /* the drive's click as a note starts */
}

static void disk_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo & 7, i, hold = 1;
    const Alg *a = &AL[algo];
    f32 gl = b->k[0], sp = b->k[1], sh = b->k[2], mo = b->k[3], age = v->age;
    f32 pitch = v->pitch + b->bend, ratio, idx, d, dm, db, dc, dw, vf, vr, wa, ck, duty, gr, seek, gm;
    f32 pa = v->ph[0], pm = v->ph[1], pw = v->ph[2], pb = v->ph[3], pc = v->ph[4];
    f32 gp = v->s[10], sk = v->s[11], vp = v->s[12], hv = v->s[9], gs = v->s[7], cl = v->s[6];

    gm = algo == 3 ? 0.35f + 0.65f * gl : algo == 6 ? 0.2f + 0.8f * gl : gl;
    pitch += a->sw * (1.0f - mo * 0.0f) * exp2fx(-age * a->swr) * (0.3f + 1.4f * mo);
    if (algo == 5) pitch += 12.0f * (mo - 0.5f) * sat(age * 0.8f) * 0.0f;
    pitch += 0.12f * (0.3f + sp) * tsin(vp) * sat(age * 3.0f);
    ratio = a->ratio + a->dr * mo;
    idx = a->idx * (0.25f + 1.6f * sh) * VEL_FM(v) * (0.2f + 0.8f * exp2fx(-age * a->dec));
    if (algo == 7) idx *= 0.6f + 0.4f * tsin(age * (3.0f + 8.0f * sp));
    d = minf(mtof(pitch) * b->isr, 0.3f);
    dm = d * ratio;
    db = d * (algo == 2 ? 1.4983f : algo == 6 ? 1.0293f : 2.0f);
    dc = d * 2.2449f;
    dw = (70.0f + 700.0f * sp) * b->isr;
    vf = (3.0f + 9.0f * sp) * b->isr;
    wa = (0.015f + 0.1f * sp) * (algo == 4 ? 3.0f : 1.0f);
    seek = (5.0f + 22.0f * sp) * b->isr;
    ck = algo == 4 ? 1.0f : 0.5f;
    duty = 1.0f - 0.75f * gm;
    gr = (6.0f + 24.0f * v->r1) * b->isr;
    vr = 1.0f;
    if (gm > 0.02f) hold += (int)(gm * gm * 14.0f);
    (void)vr;

    for (i = 0; i < n; i++) {
        f32 m = tsin(pm), im = idx * m, x, nz = noise_s(&v->u[0]), tg;
        x = tsin(pa + im);
        if (algo == 2) x = (x + 0.7f * tsin(pb + im) + 0.5f * tsin(pc + im)) * 0.55f;
        else if (algo == 6) x = (x + 0.8f * tsin(pb + im) + 0.5f * tsin(pc * 0.5f + im)) * 0.5f;
        else if (algo == 7) x = x * 0.7f + 0.3f * tsin(pb + 0.5f * im) * (0.4f + 0.6f * sh);
        else if (algo == 5) x = x * 0.7f + 0.3f * saw_bl(pb * 0.5f + pa * 0.5f, d) * mo;
        x += wa * tsin(pw) * (0.6f + 0.4f * tsin(sk));
        if (algo == 4) {                                 /* the drive seeks: a click every wrap */
            sk += seek; if (sk >= 1.0f) { sk -= 1.0f; cl = 1.0f; }
        } else {
            sk += seek * 0.3f; if (sk >= 1.0f) sk -= 1.0f;
        }
        x += cl * nz * 0.5f * ck;
        cl *= 0.965f;
        if (algo == 4) x *= 0.5f + 0.5f * sat(1.0f - 8.0f * (sk < 0.5f ? sk : 1.0f - sk));
        /* the player's skip: a gate and a hold */
        gp += gr; if (gp >= 1.0f) gp -= 1.0f;
        tg = gp < duty ? 1.0f : 0.0f;
        gs += (tg - gs) * 0.3f;
        if (--v->u[2] == 0u || v->u[2] > 64u) { v->u[2] = (uint32_t)hold; hv = x; }
        x = hv * gs;
        out[i] = x * a->lvl;
        pa += d; if (pa >= 1.0f) pa -= 1.0f;
        pm += dm; if (pm >= 1.0f) pm -= 1.0f;
        pw += dw; if (pw >= 1.0f) pw -= 1.0f;
        pb += db; if (pb >= 1.0f) pb -= 1.0f;
        pc += dc; if (pc >= 1.0f) pc -= 1.0f;
        vp += vf; if (vp >= 1.0f) vp -= 1.0f;
    }
    v->ph[0] = pa; v->ph[1] = pm; v->ph[2] = pw; v->ph[3] = pb; v->ph[4] = pc;
    v->s[10] = gp; v->s[11] = sk; v->s[12] = vp; v->s[9] = hv; v->s[7] = gs; v->s[6] = cl;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define SLX 135.0f                                       /* the slot in the forehead */
#define SLY 76.0f
#define NBLK 16
static const char *const LABEL[8] = {"LOADING", "INSERT DISK", "STARTING", "READ ERROR", "SEEKING", "UPGRADING", "REJECTED", "METAMORPHOSIS"};
static f32 ins, hold_t, ang, lev_s, pop, popv, wing, wingv, crk;
static int ph_st, blocks, inited;
static uint32_t seen_n;

static const f32 FACE[] = {134, 66, 137, 90, 150, 110, 138, 118, 142, 128, 136, 134, 138, 148, 124, 160, 114, 168, 112, 176};

static APART void head(f32 a, f32 shine)
{
    f32 cr[40];
    int i;
    for (i = 0; i < 20; i++) {
        cr[i * 2] = 92.0f + 44.0f * cos_turns((f32)i * 0.05f);
        cr[i * 2 + 1] = 88.0f + 54.0f * sin_turns((f32)i * 0.05f);
    }
    g_poly(cr, 20, 1, 1.4f, 0.4f * a);
    g_poly(FACE, 10, 0, 1.5f, 0.55f * a);
    g_line(60.0f, 140.0f, 56.0f, 176.0f, 1.4f, 0.4f * a);
    g_ellipse(119.0f, 93.0f, 5.0f, 2.0f, 1.2f, 0.5f * a);
    g_ellipse(SLX, SLY, 8.0f, 2.0f, 1.4f, (0.55f + 0.3f * shine) * a);
}

/* a CD seen from above at an angle: rings with a changing sheen, one highlight going round */
static APART void cd(f32 x, f32 y, f32 rx, f32 ry, f32 sheen, f32 spin, f32 a)
{
    int i;
    f32 c = cos_turns(spin), s = sin_turns(spin);
    for (i = 0; i < 2; i++) {
        f32 k = 0.35f + 0.65f * (f32)(i + 1) * (1.0f / 3.0f);
        g_ellipse(x, y, rx * k, ry * k, 1.2f, a * (0.3f + 0.4f * sat(0.5f + 0.5f * tsin((f32)i * 0.27f + spin * 0.5f + sheen))));
    }
    g_ellipse(x, y, rx, ry, 1.4f, a * 0.8f);
    g_ellipse(x, y, rx * 0.2f, ry * 0.2f, 1.2f, a * 0.6f);
    g_line(x + c * rx * 0.25f, y + s * ry * 0.25f, x + c * rx * 0.95f, y + s * ry * 0.95f, 1.6f, a * (0.5f + 0.5f * sheen));
    g_line(x - c * rx * 0.25f, y - s * ry * 0.25f, x - c * rx * 0.95f, y - s * ry * 0.95f, 1.2f, a * 0.4f * sheen);
}

/* the demon hand from above, claws round the disk's rim */
static APART void hand(f32 x, f32 y, f32 rx, f32 ry, f32 sc, f32 a)
{
    f32 px = x + rx + 20.0f * sc, py = y - 16.0f * sc;
    int j;
    g_beam(px + 55.0f, -6.0f, px, py, 15.0f * sc, 10.0f * sc, 0.6f * a, 0.6f * a, 0.4f);
    g_disc(px, py, 9.0f * sc, 0.6f * a);
    for (j = 0; j < 4; j++) {
        f32 t = -0.32f + 0.08f * (f32)j, rx0 = x + rx * cos_turns(t), ry0 = y + ry * sin_turns(t);
        g_beam(px, py, rx0, ry0, 4.0f * sc, 1.5f * sc, 0.7f * a, 0.7f * a, 0.3f);
        g_line(rx0, ry0, rx0 - 4.0f, ry0 + 5.0f * sc, 1.3f, a);
    }
    g_beam(px, py, x + rx * 0.95f, y + ry * 0.4f, 5.0f * sc, 1.5f * sc, 0.6f * a, 0.6f * a, 0.3f);
}

static APART void bar(f32 y, int n, f32 off, f32 a, int frame)
{
    int i;
    f32 p[8] = {50.0f, 0.0f, 190.0f, 0.0f, 190.0f, 0.0f, 50.0f, 0.0f};
    p[1] = p[3] = y; p[5] = p[7] = y + 14.0f;
    if (frame) g_poly(p, 4, 1, 1.4f, 0.55f * a);
    for (i = 0; i < n; i++)
        g_rect(54.0f + 8.5f * (f32)i + off, y + 3.0f, 6.5f, 8.0f, 0.75f * a);
}

static SMALL void disk_draw(const Vis *vis)
{
    int algo = (vis->algo_t < 0.5f ? vis->algo_prev : vis->algo) & 7, i, nb;
    f32 dt = vis->dt, t = vis->t, gl = vis->k[0], sp = vis->k[1], sh = vis->k[2], mo = vis->k[3];
    f32 fade = 0.3f + 0.7f * absf(2.0f * vis->algo_t - 1.0f), lev, q, cx, cy, rx, ry, a, hs, fl, jit = 0.0f;
    uint32_t *r = vis->rng;

    if (vis->fresh || !inited) { inited = 1; ins = 0.0f; ph_st = 0; seen_n = vis->notes; blocks = 3; }
    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = sat(lev_s * 2.0f);
    if (vis->notes != seen_n) {
        seen_n = vis->notes; popv += 2.0f; wingv += 6.0f; crk = minf(1.4f, crk + 0.4f);
        if (ph_st == 0) ph_st = 1;
        blocks = blocks >= NBLK ? 1 : blocks + 1;
        if (algo == 3 && (rng_next(r) & 3u) == 0u) blocks = imax(1, blocks - 4);
    }
    spring_z(&pop, &popv, 0.0f, 18.0f, 0.3f, dt);
    spring_z(&wing, &wingv, 0.0f, 9.0f, 0.18f, dt);
    crk = maxf(0.0f, crk - dt * 0.35f);
    ang += dt * (0.15f + 1.5f * sp + 1.2f * lev);
    if (ang > 1.0f) ang -= 1.0f;
    if (ph_st == 1) {
        ins += dt * (algo == 1 ? 2.2f : 1.3f);
        if (ins >= 1.0f) { ins = 1.0f; ph_st = 2; hold_t = 0.6f; }
    } else if (ph_st == 2) {
        hold_t -= dt;
        if (hold_t <= 0.0f) { ph_st = 0; ins = 0.0f; }
    }
    q = smooth01(ins);
    if (algo == 3 && gl > 0.05f) {                       /* the skip: it keeps jumping back */
        q = fractf(q * 3.0f * (0.5f + gl)) * 0.34f + q * 0.66f;
        jit = (f32)(int)(fractf(t * 7.0f) * 3.0f) * 3.0f * gl;
    }
    cx = SLX; cy = 44.0f + (SLY - 48.0f) * q;
    rx = 30.0f * (1.0f - 0.9f * q * q); ry = 11.0f * (1.0f - 0.8f * q * q);
    a = fade;
    hs = 0.8f + 0.5f * mo;
    nb = blocks;
    head(a, sh);
    if (algo == 2) {                                     /* BOOT: a window round the loading bar */
        g_rect(36.0f, 146.0f, 168.0f, 8.0f, 0.3f * a);
        g_poly((const f32[]){36.0f, 146.0f, 204.0f, 146.0f, 204.0f, 190.0f, 36.0f, 190.0f}, 4, 1, 1.4f, 0.5f * a);
        g_line(188.0f, 150.0f, 198.0f, 150.0f, 1.2f, 0.6f * a);
    }
    if (ph_st != 2 || hold_t > 0.3f) {
        if (jit > 0.0f) cd(cx + jit, cy, rx, ry, sh, 1.0f - ang, a * 0.3f);
        cd(cx, cy, rx, ry, sh, ang, a);
        hand(cx, cy, rx, ry, hs, a);
    }
    fl = sat(pop * 0.5f) + (ph_st == 2 ? hold_t : 0.0f);
    if (fl > 0.05f) g_glow(SLX, SLY, 10.0f + 10.0f * mo, sat(fl) * (0.3f + 0.5f * sh) * a);
    switch (algo) {
    case 1:                                              /* speed lines above the hand */
        for (i = 0; i < 3; i++) g_line(SLX + 30.0f + 12.0f * (f32)i, 8.0f, SLX + 22.0f + 12.0f * (f32)i, 8.0f + 18.0f * q, 1.2f, 0.4f * a * (1.0f - q));
        break;
    case 4:
        for (i = 0; i < 2; i++) {
            f32 p = fractf(t * (0.3f + sp) + 0.5f * (f32)i);
            g_ring(SLX, SLY, 6.0f + p * 60.0f, 1.2f, 0.45f * (1.0f - p) * (0.3f + lev) * a);
        }
        break;
    case 5:
        for (i = 0; i < 3; i++) {
            f32 p = fractf(t * 0.6f + (f32)i * 0.33f);
            g_line(160.0f + 14.0f * (f32)i, 140.0f - p * 70.0f, 160.0f + 14.0f * (f32)i, 148.0f - p * 70.0f, 1.6f, 0.6f * (1.0f - p) * a);
        }
        g_text(196.0f, 160.0f, nb < 10 ? "0%" : "99%", 8.0f, 1.2f, 0.5f * a, 1);
        break;
    case 7:
        for (i = 0; i < 2; i++) {                        /* wings from the back of the head */
            f32 w = (16.0f + 20.0f * mo) * (0.5f + 0.5f * sat(0.4f + wing));
            g_ellipse(44.0f - w * 0.5f, 66.0f + 34.0f * (f32)i, w, w * (0.55f - 0.15f * (f32)i), 1.3f, (0.55f - 0.1f * (f32)i) * a);
            g_ellipse(44.0f - w * 0.5f, 66.0f + 34.0f * (f32)i, w * 0.5f, w * 0.25f, 1.2f, 0.35f * a);
        }
        break;
    default: break;
    }
    if (algo == 6 || gl > 0.05f) {                       /* cracks run out of the slot */
        int nc = (int)(sat(crk) * 5.0f * (algo == 6 ? 1.0f : gl * 0.8f)) + (algo == 6 && gl > 0.3f ? 1 : 0);
        for (i = 0; i < nc; i++) {
            f32 ax = SLX, ay = SLY, an = 0.02f + 0.07f * (f32)i + 0.05f * gl;
            int j;
            for (j = 0; j < 3; j++) {
                f32 nx = ax - 13.0f * cos_turns(an + 0.05f * (f32)(j & 1)), ny = ay + 13.0f * sin_turns(an + 0.1f) + 3.0f;
                g_line(ax, ay, nx, ny, 1.2f, 0.7f * a);
                ax = nx; ay = ny;
            }
        }
    }
    if (algo == 6) {
        f32 sh2 = 2.0f * gl * sin_turns(t * 6.0f);
        g_line(198.0f + sh2, 170.0f, 212.0f + sh2, 184.0f, 1.8f, 0.45f * a * (0.4f + crk));
        g_line(212.0f + sh2, 170.0f, 198.0f + sh2, 184.0f, 1.8f, 0.45f * a * (0.4f + crk));
    }
    bar(170.0f, nb, algo == 6 ? 2.0f * gl * sin_turns(t * 8.0f) : 0.0f, a, 1);
    g_text(52.0f, 190.0f - (algo == 2 ? 0.0f : 0.0f), LABEL[algo], 7.0f, 1.1f, 0.5f * a, 0);
}

const InstDef inst_disk = {
    "DISK",
    {170, 200, 255},
    {"GLITCH", "SPIN", "SHINE", "MORPH"},
    {"DISK", "INSERT", "BOOT", "SKIP", "SEEK", "UPGRADE", "REJECT", "IMAGINL"},
    {{50, 50, 20, 15}, 0, {0, 50, 100, 80}, {0, 55, 0, 0}, {0, 3, 18, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    disk_block, disk_note, disk_render, 0, disk_draw,
};
