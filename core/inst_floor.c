/* FLOOR: inspired by "That's My Floor" (Magdalena Bay, Imaginal Disk): a 90s music-video dance floor shot
 * handheld through a fisheye lens, guitar solos over electronic rock. Synthesized only: a saw through a
 * soft-clip and a cab-like low-pass, with pitch-bend wails and power chords, or a punchy synth bass.
 * The picture is a barrel-warped tile floor with one dancer, the frame shaking on every note, and an
 * elevator's floor number in the corner.
 *
 *   K1 DRIVE  gain into the clipper     tiles light brighter
 *   K2 BEND   pitch scoop / wail depth   the grid bulges more
 *   K3 TONE   cab low-pass opens         the spotlight widens
 *   K4 PUNCH  attack transient           the camera shakes harder
 *
 * FLOOR a lead with a scoop, SOLO a vibrato wail, POWER root-fifth-octave chords, FISHEYE a wide detuned
 * pair, ELEVATR a pulse bass with a sub, DANCE a filter-pumping saw, RIFF a palm-muted chug, WAIL a
 * dive-bombing screamer with a harmonic.
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
static const f32 LEVEL[8] = {0.55f, 0.55f, 0.45f, 0.5f, 0.6f, 0.5f, 0.6f, 0.5f};

static void floor_block(const Blk *b) { (void)b; }

static void floor_note(Voice *v, const Blk *b)
{
    (void)b;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        for (i = 0; i < 6; i++) v->s[i] = 0.0f;
        v->ph[1] = v->r1;
    }
}

static void floor_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo, i;
    f32 dr = b->k[0], bd = b->k[1], tn = b->k[2], pu = b->k[3], age = v->age;
    f32 pitch = v->pitch + b->bend, g, fc, q = 0.8f, sub = 0.0f, dec = 1.0f, d, d2, d3, hm = 0.0f;
    f32 pa = v->ph[0], pb = v->ph[1], pc = v->ph[2], pd = v->ph[3], pe = v->ph[4];
    f32 click = pu * exp2fx(-age * 50.0f);
    Svf cab, mid;

    switch (algo) {
    case 0: pitch -= bd * 3.0f * exp2fx(-age * 9.0f); break;                                     /* FLOOR */
    case 1: pitch += bd * 0.8f * sat(age * 1.5f) * tsin(age * 5.5f) + bd * 2.0f * sat(age - 0.25f) * 0.5f; break;   /* SOLO */
    case 2: pitch -= bd * 0.6f * exp2fx(-age * 14.0f); break;              /* POWER */
    case 3: break;                                                                    /* FISHEYE */
    case 4: pitch -= 12.0f; sub = 0.7f; pitch -= bd * 5.0f * exp2fx(-age * 16.0f); break;        /* ELEVATR */
    case 5: pitch -= 12.0f; break;                                                               /* DANCE */
    case 6: dec = exp2fx(-age * (14.0f - 9.0f * bd)); break;                                     /* RIFF */
    default: pitch += bd * 7.0f * exp2fx(-age * 2.2f) - bd * 5.0f * sat(age - 0.4f) * 0.3f; hm = 0.45f; break;   /* WAIL */
    }
    d = minf(mtof(pitch) * b->isr, 0.3f);
    d2 = d * (algo == 2 ? 1.4983f : algo == 3 ? 1.0f + 0.004f + 0.02f * bd : 1.0f);
    d3 = d * 2.0f;
    g = 1.5f + dr * 12.0f + 3.0f * click * 4.0f;
    if (algo == 5) g = 1.0f + dr * 6.0f;
    fc = 500.0f * exp2fx(tn * 3.4f + click * 2.0f + (algo == 5 ? 1.5f * exp2fx(-age * 4.0f) * (0.4f + bd) : 0.0f));
    if (algo == 6) fc *= 0.5f + dec;
    svf_set(&cab, fc, q, b->isr);
    svf_set(&mid, 1100.0f, 1.6f, b->isr);

    for (i = 0; i < n; i++) {
        f32 x, lo, bp, lo2, bp2, y;
        switch (algo) {
        case 2: x = (saw_bl(pa, d) + 0.8f * saw_bl(pb, d2) + 0.6f * saw_bl(pc, d3)) * 0.4f; break;
        case 3: x = (saw_bl(pa, d) + saw_bl(pb, d2) + saw_bl(pc, d * (1.0f - 0.006f - 0.02f * bd))) * 0.35f; break;
        case 4: x = pulse_bl(pa, d, 0.35f + 0.15f * tsin(age * 1.3f)) * 0.7f + sub * tsin(pd); break;
        case 5: x = saw_bl(pa, d) * 0.6f + pulse_bl(pb, d, 0.5f) * 0.4f; break;
        case 6: x = (saw_bl(pa, d) * 0.7f + pulse_bl(pb, d, 0.3f) * 0.4f) * dec; break;
        case 7: x = saw_bl(pa, d) + hm * tsin(pe); break;
        default: x = saw_bl(pa, d) + 0.3f * tsin(pd); break;
        }
        x = softclip(x * g);
        SVF_TICK(cab, &v->s[0], x, lo, bp);
        SVF_TICK(mid, &v->s[2], lo, lo2, bp2);
        y = lo + bp2 * 0.5f;
        out[i] = y * LEVEL[algo];
        pa += d; if (pa >= 1.0f) pa -= 1.0f;
        pb += d2; if (pb >= 1.0f) pb -= 1.0f;
        pc += algo == 2 ? d3 : d * (1.0f - 0.006f - 0.02f * bd); if (pc >= 1.0f) pc -= 1.0f;
        pd += algo == 4 ? d * 0.5f : d * 0.5f; if (pd >= 1.0f) pd -= 1.0f;
        pe += d * 2.0f; if (pe >= 1.0f) pe -= 1.0f;
    }
    v->ph[0] = pa; v->ph[1] = pb; v->ph[2] = pc; v->ph[3] = pd; v->ph[4] = pe;
}

/* ---- picture ---------------------------------------------------------------------------- */
#define GN 5                                     /* tiles a side */
static f32 shake, lev_s;
static uint32_t seen_n, step_n;
static int floor_no = 1, dir = 1;

/* a grid point (u, v in -1..1) through a barrel lens: the middle bulges out, the corners pull in */
static SMALL void fish(f32 u, f32 v, f32 k, f32 *x, f32 *y)
{
    f32 f = 1.0f / (1.0f + k * (u * u + v * v));
    *x = 120.0f + 128.0f * u * f * (1.0f + k * 0.5f);
    *y = 126.0f + 112.0f * v * f * (1.0f + k * 0.5f);
}

static APART void quad(int i, int j, f32 k, f32 a)
{
    f32 p[8], s = 2.0f / (f32)GN;
    f32 u0 = -1.0f + (f32)i * s, v0 = -1.0f + (f32)j * s;
    fish(u0 + 0.04f, v0 + 0.04f, k, &p[0], &p[1]);
    fish(u0 + s - 0.04f, v0 + 0.04f, k, &p[2], &p[3]);
    fish(u0 + s - 0.04f, v0 + s - 0.04f, k, &p[4], &p[5]);
    fish(u0 + 0.04f, v0 + s - 0.04f, k, &p[6], &p[7]);
    g_fill(p, 4, a);
}

static APART void gridline(int idx, int vert, f32 k, f32 a)
{
    f32 p[12], c = -1.0f + (f32)idx * (2.0f / (f32)GN);
    int m;
    for (m = 0; m < 6; m++) {
        f32 t = -1.0f + (f32)m * (2.0f / 5.0f);
        if (vert) fish(c, t, k, &p[m * 2], &p[m * 2 + 1]);
        else fish(t, c, k, &p[m * 2], &p[m * 2 + 1]);
    }
    g_poly(p, 6, 0, 1.2f, a);
}

static APART void dancer(f32 x, f32 y, f32 ph, f32 amp, int gtr, f32 bend)
{
    f32 sw = sin_turns(ph), hy = y - 30.0f - 2.0f * absf(sw) * amp, sh = y - 20.0f;
    g_disc(x + 2.0f * sw * amp, hy - 6.0f, 4.5f, 1.0f);
    g_line(x + 1.5f * sw * amp, hy, x, y - 8.0f, 3.0f, 1.0f);
    g_line(x, y - 8.0f, x - 6.0f - 4.0f * sw * amp, y, 2.4f, 1.0f);
    g_line(x, y - 8.0f, x + 6.0f + 4.0f * sw * amp, y, 2.4f, 1.0f);
    if (gtr) {                                   /* the guitar: a neck at a slant that bends, a body at the hip */
        g_line(x - 8.0f, sh + 6.0f, x + 22.0f, sh - 14.0f - 14.0f * bend, 1.6f, 1.0f);
        g_ellipse(x - 5.0f, sh + 8.0f, 7.0f, 5.0f, 1.4f, 1.0f);
        g_line(x + 2.0f, sh - 2.0f, x + 12.0f, sh - 8.0f - 8.0f * bend, 2.0f, 1.0f);
    } else {
        g_line(x, sh, x - 12.0f, sh - 12.0f * sw * amp - 4.0f, 2.0f, 1.0f);
        g_line(x, sh, x + 12.0f, sh - 12.0f * sw * amp * -1.0f - 4.0f, 2.0f, 1.0f);
    }
}

static SMALL void floor_draw(const Vis *vis)
{
    int algo = vis->algo_t < 0.5f ? vis->algo_prev : vis->algo, i, j, step;
    f32 dt = vis->dt, t = vis->t, dr = vis->k[0], bd = vis->k[1], tn = vis->k[2], pu = vis->k[3];
    f32 fade = 0.25f * (f32)(int)(0.3f * 4.0f + 2.8f * absf(2.0f * vis->algo_t - 1.0f)), lev, k = 0.28f + 0.5f * bd + (algo == 3 ? 0.35f : 0.0f);
    f32 ox = 0.0f, oy = 0.0f, dx = 120.0f, ph, bendv = bd, ba;
    char num[4];
    uint32_t *r = vis->rng;

    if (vis->fresh) { seen_n = vis->notes; shake = 0.0f; }
    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = (f32)(int)(sat(lev_s * 2.0f) * 3.0f) * (1.0f / 3.0f);
    if (vis->notes != seen_n) {
        seen_n = vis->notes;
        shake = 1.0f;
        dir = vis->last_pitch >= 60.0f ? 1 : -1;
        floor_no = 1 + (int)(vis->last_pitch) % 12;
    }
    shake = maxf(0.0f, shake - dt * 22.0f);
    if (shake > 0.0f) {                          /* the handheld jolt, whole pixels, dying out to a still frame */
        f32 a = shake * (1.0f + 3.5f * pu);
        ox = (f32)(int)(a * rng_s(r));
        oy = (f32)(int)(a * rng_s(r));
    }
    g_origin(ox, oy);
    step = ifloor(t * 0.5f);
    if (step != (int)step_n) step_n = (uint32_t)step;

    /* the tiles: lit ones by the algorithm's pattern, changing once every half second */
    for (j = 0; j < GN; j++)
        for (i = 0; i < GN; i++) {
            int lit = 0;
            f32 a = (0.18f + 0.4f * dr) * fade;
            switch (algo) {
            case 0: lit = ((i + j + step) & 1) == 0; break;
            case 1: lit = i == 2 + (step & 1) || i == 3; a *= 0.7f; break;
            case 2: lit = ((i * 7 + j * 3 + step) % 5) == 0; break;
            case 3: lit = ((i ^ j) + step) % 3 == 0; break;
            case 4: lit = j == (step % GN); break;
            case 5: lit = i == (step % GN) || j == ((step / 2) % GN); break;
            case 6: lit = ((i * 5 + j * 11) ^ step) % 4 == 0; break;
            default: lit = (i + j) % 2 == 1 && ((i + step) % 3 != 0); break;
            }
            if (lit) quad(i, j, k, a);
        }
    for (i = 0; i <= GN; i++) {
        gridline(i, 1, k, 0.55f * fade);
        gridline(i, 0, k, 0.55f * fade);
    }

    /* a spotlight from above: its width is the tone */
    if (algo == 1 || algo == 7) {
        f32 sx = 120.0f + 30.0f * (f32)(int)(2.0f * sin_turns(t * 0.05f)) * 0.5f;
        g_beam(sx, -6.0f, 120.0f, 168.0f, 3.0f, 20.0f + 40.0f * tn, 0.5f * fade, 0.1f * fade, 1.0f);
        dx = sx;
    }
    if (algo == 2) {                             /* a chord: rings go out from the dancer on each note */
        f32 p = 1.0f - shake;
        g_ring(120.0f, 160.0f, 10.0f + 90.0f * p, 1.4f, 0.7f * shake * fade);
    }
    if (algo == 6) {                             /* the crowd: heads bobbing along the bottom */
        for (i = 0; i < 9; i++)
            g_disc(14.0f + (f32)i * 26.0f, 214.0f - 4.0f * absf(sin_turns(t * 1.5f + (f32)i * 0.3f)) * (0.3f + lev), 7.0f, 0.2f * fade);
    }
    if (algo == 4) {                             /* the doors: two slabs that part with the notes */
        f32 o = 6.0f + 20.0f * sat(lev * 2.0f);
        g_rect(100.0f - o, 40.0f, 20.0f, 60.0f, 0.3f * fade);
        g_rect(120.0f + o - 20.0f + 20.0f, 40.0f, 20.0f, 60.0f, 0.3f * fade);
    }

    /* the dancer: a lone figure, moving on the beat */
    ph = (f32)ifloor(vis->beat * 4.0f) * 0.125f;
    ba = algo == 7 ? 1.0f : algo == 1 ? 0.6f : 0.0f;
    dancer(dx, 190.0f, algo == 5 ? ph * 4.0f : ph, 0.5f + lev, algo == 1 || algo == 7 || algo == 0, ba * bendv);
    g_origin(0.0f, 0.0f);

    /* the elevator's indicator: the floor and an arrow, in the corner, still by the camera */
    g_rect(188.0f, 46.0f, 40.0f, 24.0f, 0.1f);
    g_rect(188.0f, 46.0f, 40.0f, 1.5f, 0.8f); g_rect(188.0f, 68.5f, 40.0f, 1.5f, 0.8f);
    g_rect(188.0f, 46.0f, 1.5f, 24.0f, 0.8f); g_rect(226.5f, 46.0f, 1.5f, 24.0f, 0.8f);
    num[0] = (char)('0' + floor_no / 10); num[1] = (char)('0' + floor_no % 10); num[2] = 0;
    if (floor_no < 10) { num[0] = num[1]; num[1] = 0; }
    g_text(200.0f, 51.0f, num, 14.0f, 1.8f, 1.0f, 1);
    {
        f32 ay = dir > 0 ? 58.0f : 60.0f, ah = dir > 0 ? -6.0f : 6.0f, p[6];
        p[0] = 216.0f; p[1] = ay + ah; p[2] = 221.0f; p[3] = ay; p[4] = 211.0f; p[5] = ay;
        g_fill(p, 3, 0.9f);
    }
}

const InstDef inst_floor = {
    "FLOOR",
    {255, 150, 60},
    {"DRIVE", "BEND", "TONE", "PUNCH"},
    {"FLOOR", "SOLO", "POWER", "FISHEYE", "ELEVATR", "DANCE", "RIFF", "WAIL"},
    {{45, 50, 55, 45}, 0, {2, 55, 100, 46}, {0, 55, 0, 0}, {10, 4, 34, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.3f,
    floor_block, floor_note, floor_render, 0, floor_draw,
};
