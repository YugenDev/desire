/* LOVE: inspired by "Love Is Everywhere" (Magdalena Bay, Imaginal Disk). A theremin: a nearly pure sine
 * lead with a hand-wobble vibrato that deepens as the note goes on, a glide into every note and a little
 * breath, or a warm detuned pad around it. The picture is a theremin with its rod and loop, rings
 * going out of the antenna, a hand whose distance from the rod follows the pitch, and hearts blooming
 * out of the notes in nested outlines.
 *
 *   K1 GLIDE   how far and how slowly a note slides in   the hand's reach, the hearts' travel
 *   K2 VIBRA   the hand's wobble                          the hand shakes
 *   K3 WARMTH  harmonics and a darker tone                a bigger bloom of hearts
 *   K4 AIR     breath in the tone                         more rings from the antenna
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
typedef struct LAlgo {
    f32 tri, h2;                                 /* triangle against sine, the 2nd and 3rd partials at WARMTH full */
    f32 det;                                     /* a detuned pair around the lead (0 = none), in 1/4 percent */
    f32 vib, vrate, vdeep;                       /* vibrato: semitones, Hz, seconds until it is full */
    f32 scoop, stime;                            /* the glide in: semitones, seconds (at GLIDE half) */
    f32 trem, bell;                              /* a slow tremolo, a bell partial that dies */
    f32 cut, gain;                               /* low-pass Hz at WARMTH 0.4, level */
} LAlgo;

static const LAlgo LA[NALGO] = {
    {0.25f, 0.30f, 0.0f, 0.35f, 5.4f, 0.60f, 2.5f, 0.09f, 0.00f, 0.0f, 3200.0f, 0.95f},   /* LOVE */
    {0.00f, 0.50f, 0.0f, 0.60f, 6.2f, 0.35f, 4.0f, 0.12f, 0.00f, 0.0f, 4200.0f, 0.61f},   /* THEREMN */
    {0.10f, 0.25f, 0.0f, 0.20f, 5.0f, 1.00f, 9.0f, 0.25f, 0.00f, 0.0f, 3600.0f, 0.67f},   /* GLIDE */
    {0.15f, 0.35f, 0.0f, 1.30f, 3.8f, 0.30f, 3.0f, 0.10f, 0.25f, 0.0f, 3000.0f, 0.90f},   /* WOBBLE */
    {0.30f, 0.20f, 0.0f, 0.30f, 5.6f, 0.50f, 2.0f, 0.08f, 0.00f, 0.5f, 3800.0f, 0.93f},   /* HEARTS */
    {0.50f, 0.15f, 1.0f, 0.25f, 4.6f, 0.80f, 3.0f, 0.15f, 0.00f, 0.0f, 2600.0f, 0.91f},   /* HALO */
    {0.80f, 0.50f, 1.6f, 0.30f, 5.0f, 0.90f, 1.5f, 0.10f, 0.00f, 0.0f, 1700.0f, 0.85f},   /* CHOIR */
    {0.20f, 0.25f, 0.6f, 1.00f, 2.8f, 0.50f, 6.0f, 0.30f, 0.50f, 0.0f, 2800.0f, 1.0f},    /* SPACE */
};

static void love_block(const Blk *b) { (void)b; }

static void love_note(Voice *v, const Blk *b)
{
    int i;
    (void)b;
    v->u[0] = 0x10E5EA11u + v->idx * 2654435u + v->serial * 40503u;
    if (v->env < 0.001f) {
        for (i = 0; i < 6; i++) v->ph[i] = 0.0f;
        for (i = 0; i < 3; i++) v->s[i] = 0.0f;
    }
}

static void love_render(Voice *v, const Blk *b, f32 *out, int n)
{
    const LAlgo *a = &LA[b->algo];
    f32 kg = b->k[0], kv = b->k[1], kw = b->k[2], ka = b->k[3];
    f32 base = mtof(v->pitch + b->bend) * b->isr;
    f32 age = v->age, age1 = age + (f32)n * b->isr;
    f32 sa = a->scoop * (0.2f + 1.6f * kg), gt = a->stime * (0.5f + 1.5f * kg), dir = v->r1 < 0.3f ? 1.0f : -1.0f;
    f32 ra = exp2fx(dir * sa * exp2fx(-1.4427f * age / gt) * (1.0f / 12.0f));
    f32 rb = exp2fx(dir * sa * exp2fx(-1.4427f * age1 / gt) * (1.0f / 12.0f));
    f32 f = base * ra, df = (base * rb - f) / (f32)n;
    f32 vm = 0.0578f * a->vib * (0.1f + 1.8f * kv);
    f32 vd = vm * sat((age - 0.05f) / a->vdeep), dd = (vm * sat((age1 - 0.05f) / a->vdeep) - vd) / (f32)n;
    f32 h2 = a->h2 * (0.15f + 1.7f * kw), nrm = 1.0f / (1.0f + 0.8f * h2);
    f32 c = clampf(a->cut * 1.9f * exp2fx(-2.25f * kw * (0.4f + 0.6f * kw)) * b->isr * H1_TAU, 0.02f, 0.95f);
    f32 bl = a->bell * exp2fx(-6.0f * age), dt3 = a->det * 0.0035f, air = ka * 0.5f;
    f32 vr = a->vrate * b->isr, tr = 5.5f * b->isr;
    int i;
    for (i = 0; i < n; i++) {
        f32 fv = f * (1.0f + vd * tsin(v->ph[3])), ph = v->ph[0], x, nz;
        x = (1.0f - a->tri) * tsin(ph) + a->tri * (4.0f * absf(fractf(ph + 0.25f) - 0.5f) - 1.0f);
        x = (x + h2 * tsin(ph * 2.0f) + 0.5f * h2 * tsin(ph * 3.0f)) * nrm;
        if (a->det > 0.0f) {                     /* the pad: a pair either side */
            x = 0.6f * x + 0.35f * (tsin(v->ph[1]) + tsin(v->ph[2]));
            v->ph[1] = fractf(v->ph[1] + fv * (1.0f + dt3));
            v->ph[2] = fractf(v->ph[2] + fv * (1.0f - dt3 * 1.3f));
        }
        if (bl > 0.001f) x += bl * tsin(v->ph[4]);
        v->s[0] += c * (x - v->s[0]);
        x = v->s[0];
        if (a->trem > 0.0f) x *= 1.0f - a->trem * (0.5f + 0.5f * tsin(v->ph[5]));
        nz = noise_s(&v->u[0]);
        v->s[1] += 0.25f * (nz - v->s[1]);
        out[i] = (x + air * v->s[1]) * a->gain;
        v->ph[0] = fractf(ph + fv);
        v->ph[3] = fractf(v->ph[3] + vr);
        v->ph[4] = fractf(v->ph[4] + fv * 3.0f);
        v->ph[5] = fractf(v->ph[5] + tr);
        f += df;
        vd += dd;
    }
}

/* ---- picture ---------------------------------------------------------------------------- */
#define NH 5
#define AX 156.0f                                /* the pitch rod: x, and the top's y */
#define AY 84.0f
typedef struct LScene {
    uint8_t big, kal, rain, halo, sun, rings, stars, dbl;
} LScene;
static const LScene LS[NALGO] = {
    {3, 0, 0, 0, 0, 3, 14, 0},                   /* LOVE: hearts behind the theremin */
    {0, 0, 0, 0, 0, 4, 10, 0},                   /* THEREMN: the instrument alone */
    {0, 0, 1, 0, 0, 2, 12, 0},                   /* GLIDE: heart rain */
    {0, 1, 0, 0, 0, 3, 12, 0},                   /* WOBBLE: kaleidoscope hearts */
    {2, 0, 0, 0, 0, 2, 10, 1},                   /* HEARTS: blooms by twos */
    {0, 0, 0, 1, 0, 3, 12, 0},                   /* HALO: hearts circle the hand */
    {0, 0, 0, 0, 1, 2, 6, 0},                    /* CHOIR: a sunrise of hearts */
    {0, 0, 0, 0, 0, 3, 34, 0},                   /* SPACE: purple sky */
};

/* a heart's outline, 16 points, 1 = its depth */
static const f32 HT[32] = {
    0.00f, -0.29f, 0.05f, -0.45f, 0.33f, -0.68f, 0.74f, -0.61f, 0.94f, -0.24f, 0.74f, 0.19f, 0.33f, 0.57f, 0.05f, 0.87f,
    0.00f, 1.00f, -0.05f, 0.87f, -0.33f, 0.57f, -0.74f, 0.19f, -0.94f, -0.24f, -0.74f, -0.61f, -0.33f, -0.68f, -0.05f, -0.45f,
};

typedef struct Heart { f32 x, y, age, a, vy; } Heart;
static Heart hs[NH];
static f32 hp, hpv;
static int hslot;
static uint32_t seen;

static APART void heart(f32 cx, f32 cy, f32 s, f32 w, f32 a)
{
    f32 xy[32];
    int i;
    for (i = 0; i < 16; i++) {
        xy[i * 2] = cx + HT[i * 2] * s;
        xy[i * 2 + 1] = cy + (HT[i * 2 + 1] - 0.2f) * s;
    }
    g_poly(xy, 16, 1, w, a);
}

/* a bloom: three nested outlines coming out one after the other */
static APART void bloom(const Heart *h, f32 size, f32 a)
{
    int j;
    for (j = 0; j < 3; j++) {
        f32 ag = h->age - 0.13f * (f32)j, sc;
        ag -= fractf(ag * 6.0f) * (1.0f / 6.0f);          /* the bloom steps, not slides */
        sc = size * (0.4f + 0.3f * (f32)j) * ease_out(ag * 0.9f);
        if (sc > 1.5f) heart(h->x, h->y, sc, 1.3f, a);
    }
}

/* the battery: four little hearts on the theremin's front, filled as far as the charge goes. On USB power a beat
 * runs through them; on a low battery they blink */
static APART void charge_hearts(const Vis *vis)
{
    f32 n = 4.0f * sat(vis->batt), k = batt_blink(vis);
    int i, run = (int)(vis->t * 4.0f) % 4;
    if (vis->batt < 0.0f) return;
    for (i = 0; i < 4; i++) {
        f32 x = 118.0f + 14.0f * (f32)i, y = 196.0f, lit = sat(n - (f32)i), s = 5.0f, a;
        if (!i) lit = maxf(lit, 0.5f);                    /* (one is left to blink when empty) */
        a = sat(lit * 1.5f) * k;
        if (vis->batt_usb) {
            if (i == run) { s = 6.5f; a = 1.0f; }
            else a *= 0.55f;
        }
        if (a > 0.05f) {
            g_disc(x - 0.45f * s, y - 0.3f * s, 0.55f * s, a);
            g_disc(x + 0.45f * s, y - 0.3f * s, 0.55f * s, a);
            g_fill((const f32[]){x - 0.95f * s, y - 0.1f * s, x + 0.95f * s, y - 0.1f * s, x, y + 1.05f * s}, 3, a);
        }
        heart(x, y + 0.2f * s, s * 1.05f, 1.0f, 0.35f);
    }
}

static SMALL void love_draw(const Vis *vis)
{
    const LScene *s = &LS[vis->algo_t < 0.5f ? vis->algo_prev : vis->algo];
    f32 dt = vis->dt, t = vis->t, lv = sat(vis->level * 2.5f), vb = vis->k[1], wm = vis->k[2], ar = vis->k[3];
    f32 tq, lq, fade = 0.25f + 0.75f * absf(2.0f * vis->algo_t - 1.0f), pn, hx, hy, size = 16.0f + 18.0f * wm;
    int i, j, nr;

    if (vis->fresh) {
        seen = vis->notes;
        hp = vis->last_pitch > 30.0f ? vis->last_pitch : 60.0f;
        hpv = 0.0f;
        for (i = 0; i < NH; i++) hs[i].a = 0.0f;
    }
    if (vis->notes != seen) {                    /* a note: a heart, or two */
        f32 vel = 0.6f;
        for (i = 0; i < NVOICE; i++)
            if (vis->v[i].on && vis->v[i].age < 0.1f) { vel = (f32)vis->v[i].vel * (1.0f / 127.0f); break; }
        seen = vis->notes;
        for (j = 0; j <= s->dbl; j++) {
            Heart *h = &hs[hslot];
            f32 u = fractf(vis->last_pitch * (0.41f + 0.2f * (f32)j));
            h->x = s->rain ? 10.0f + 220.0f * u : clampf(24.0f + (vis->last_pitch - 36.0f) * 3.7f + (f32)j * 70.0f * (u - 0.5f), 24.0f, 216.0f);
            h->y = s->rain ? -8.0f : (s->sun ? 150.0f : 36.0f + 66.0f * u);
            h->vy = s->rain ? 42.0f : 0.0f;
            h->age = 0.0f;
            h->a = 0.5f + 0.5f * vel;
            hslot = (hslot + 1) % NH;
        }
    }
    spring_z(&hp, &hpv, vis->last_pitch > 30.0f ? vis->last_pitch : 60.0f, 7.0f, 0.5f, dt);
    pn = sat((hp - 36.0f) * (1.0f / 48.0f));
    pn -= fractf(pn * 24.0f) * (1.0f / 24.0f);
    tq = t - fractf(t * 8.0f) * 0.125f;               /* slow motion in steps */
    hx = 232.0f - 52.0f * pn;
    hy = 118.0f + 3.0f * sin_turns(tq * 0.9f) + (2.0f + 6.0f * vb) * lv * sin_turns(tq * 5.5f);
    lq = lv - fractf(lv * 4.0f) * 0.25f;

    fade -= fractf(fade * 3.0f) * (1.0f / 3.0f);   /* the cross-fade in three steps */
    g_dim(fade < 0.25f ? 0.25f : fade);
    for (i = 0; i < s->stars; i++)               /* purple sky: stars that stay put */
        g_disc((f32)((i * 97 + 13) % 236 + 2), (f32)((i * 53 + 7) % 120 + 4), 0.8f, 0.25f + 0.12f * (f32)(i % 4));
    if (s->sun) {                                /* the red sun, rising behind nested hearts */
        g_disc(120.0f, 178.0f, 34.0f, 0.22f);
        for (j = 0; j < 4; j++) heart(120.0f, 150.0f, 44.0f + 24.0f * (f32)j, 1.2f, 0.4f - 0.08f * (f32)j);
    }
    for (j = 0; j < s->big; j++)                 /* concentric hearts, drawn the same every frame */
        heart(110.0f, 92.0f, 30.0f + 24.0f * (f32)j, 1.2f, 0.34f - 0.07f * (f32)j);
    if (s->kal)
        for (i = 0; i < 6; i++)
            heart(120.0f + 84.0f * cos_turns((f32)i / 6.0f), 96.0f + 70.0f * sin_turns((f32)i / 6.0f), 9.0f, 1.1f, 0.32f);

    /* the theremin: the box, its legs, the dials, the pitch rod and the volume loop */
    g_mode(G_PAINT);
    g_rect(56.0f, 184.0f, 120.0f, 36.0f, 0.0f);
    g_mode(G_MAX);
    {
        static const f32 bx[8] = {56.0f, 184.0f, 176.0f, 184.0f, 176.0f, 220.0f, 56.0f, 220.0f};
        g_poly(bx, 4, 1, 1.7f, 0.9f);
    }
    g_line(64.0f, 220.0f, 60.0f, 234.0f, 1.8f, 0.7f);
    g_line(168.0f, 220.0f, 172.0f, 234.0f, 1.8f, 0.7f);
    g_ring(84.0f, 202.0f, 5.0f, 1.3f, 0.8f);
    g_ring(104.0f, 202.0f, 5.0f, 1.3f, 0.8f);
    g_line(AX, 184.0f, AX, AY, 2.2f, 0.9f);
    g_disc(AX, AY, 2.6f, 1.0f);
    g_line(66.0f, 184.0f, 66.0f, 164.0f, 1.8f, 0.8f);
    g_ellipse(66.0f, 150.0f, 11.0f, 15.0f, 1.8f, 0.9f);

    /* waves out of the rod, louder with the sound; AIR sends more of them */
    nr = (s->rings + 1) / 2 + (int)(ar * 1.5f + 0.5f);
    for (i = 0; i < nr; i++) {
        f32 u = fractf(tq * 0.45f + (f32)i / (f32)nr);
        u -= fractf(u * 6.0f) * (1.0f / 6.0f);
        g_arc(AX, AY, 6.0f + u * 62.0f, 0.3f, 0.7f, 1.3f, (1.0f - u) * clampf(0.12f + 1.5f * lq, 0.0f, 0.7f));
    }

    /* the hand: its distance from the rod is the pitch */
    g_line(hx, hy, hx + 24.0f, hy + 11.0f, 6.0f, 0.55f);
    g_disc(hx, hy, 7.0f, 0.9f);
    for (i = 0; i < 4; i++) {
        f32 an = 0.5f + ((f32)i - 1.5f) * 0.05f + 0.01f * sin_turns(t * 0.7f + (f32)i), ln = (i == 1 || i == 2) ? 15.0f : 12.0f;
        g_line(hx, hy, hx + cos_turns(an) * ln, hy + sin_turns(an) * ln, 2.4f, 0.9f);
    }
    g_line(hx, hy - 3.0f, hx - 3.0f, hy - 13.0f, 2.6f, 0.9f);
    if (s->halo) {                               /* HALO: small hearts circle the hand */
        for (i = 0; i < 6; i++) {
            f32 an = (f32)i / 6.0f + tq * 0.06f;
            heart(hx - 4.0f + 24.0f * cos_turns(an), hy + 24.0f * sin_turns(an), 4.5f, 1.1f, 0.7f);
        }
        g_ring(hx - 4.0f, hy, 32.0f, 1.1f, 0.35f);
    }

    /* the hearts of the notes */
    for (i = 0; i < NH; i++) {
        Heart *h = &hs[i];
        f32 k;
        if (h->a <= 0.01f) continue;
        h->age += dt;
        h->y += h->vy * dt;
        if (h->age > 2.6f) { h->a = 0.0f; continue; }
        k = h->a * sat((2.6f - h->age) * 1.6f);
        k -= fractf(k * 6.0f) * (1.0f / 6.0f);
        bloom(h, size, k);
        if (s->kal) {                            /* the mirror */
            Heart m = *h;
            m.x = 240.0f - h->x;
            bloom(&m, size, k);
        }
    }
    g_dim(1.0f);
    charge_hearts(vis);
}

const InstDef inst_love = {
    "ETHER",
    {255, 120, 150},
    {"GLIDE", "VIBRA", "WARMTH", "AIR"},
    {"TENDER", "THEREMN", "GLIDE", "WOBBLE", "HEARTS", "HALO", "CHOIR", "SPACE"},
    {{40, 50, 45, 25}, 0, {0, 60, 100, 78}, {0, 55, 0, 0}, {12, 4, 38, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    love_block, love_note, love_render, 0, love_draw,
};
