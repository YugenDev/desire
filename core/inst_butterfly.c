/* BUTTERFLY: inspired by "Butterfly Net" (Caroline Polachek, Desire, I Want to Turn Into You). Placeholder: a plain sine and a
 * disc, replaced by the instrument's own sound and picture. */
#include "internal.h"
#include "dsp.h"

static void butterfly_block(const Blk *b) { (void)b; }

static void butterfly_note(Voice *v, const Blk *b)
{
    (void)b;
    if (v->env < 0.001f) v->ph[0] = 0.0f;
}

static void butterfly_render(Voice *v, const Blk *b, f32 *out, int n)
{
    f32 f = mtof(v->pitch + b->bend) * b->isr, ph = v->ph[0];
    int i;
    for (i = 0; i < n; i++) {
        out[i] = tsin(ph) * (0.2f + 0.8f * b->k[0]);
        ph += f;
        if (ph >= 1.0f) ph -= 1.0f;
    }
    v->ph[0] = ph;
}

static void butterfly_draw(const Vis *vis)
{
    g_disc(120.0f, 120.0f, 40.0f + 30.0f * vis->k[0], 1.0f);
}

const InstDef inst_butterfly = {
    "BUTTERFLY",
    {255, 214, 120},
    {"ONE", "TWO", "THREE", "FOUR"},
    {"A", "B", "C", "D", "E", "F", "G", "H"},
    {{50, 50, 50, 50}, 0, {0, 60, 100, 78}, {0, 55, 0, 0}, {12, 4, 38, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    butterfly_block, butterfly_note, butterfly_render, 0, butterfly_draw,
};
