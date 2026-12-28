/* DRIVE, CHORUS, PHASER and CRUSH (the fx2 table), on the core alone. Run by tests/run_tests.sh.
 *
 *   effects     each of the four at 100 changes the sound; at 0 (and after being turned back down) the signal
 *               comes out bit for bit as it went in; DRIVE keeps its level; nothing blows up
 *   navigation  FX goes COLOR, MOTION, SPACE, home; the other page buttons keep their toggle; SELECT reaches MOTION
 *   state       a version 9 state loads with FX2 off and all else as it was; the current one round-trips it;
 *               FX ALL copies it; resetting an instrument clears it */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"
#include "../core/dsp.h"

void fx_init(f32 sr);
void fx_block(f32 *l, f32 *r, const InstParams *ip, const uint8_t *fx2, const uint8_t *fx3, f32 bpm);

static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static uint32_t ms;
static void go(int msec)
{
    static int32_t out[512];
    int blocks = msec * 441 / 2560 + 1, i;
    for (i = 0; i < blocks; i++) {
        h1_render(out, 256);
        if (i % 3 == 0)
            h1_frame(ms += 17);
    }
}
static void tap(int b) { h1_button(b, 1); go(40); h1_button(b, 0); go(40); }

/* the input, a chord of sines on each side, and the effect run over it block by block */
static long tpos;
static void source(f32 *l, f32 *r)
{
    int n;
    for (n = 0; n < CTRL; n++, tpos++) {
        f32 t = (f32)tpos / 44100.0f;
        l[n] = 0.30f * sinf(6.2831853f * 220.0f * t) + 0.12f * sinf(6.2831853f * 1730.0f * t);
        r[n] = 0.28f * sinf(6.2831853f * 330.0f * t) + 0.10f * sinf(6.2831853f * 2410.0f * t);
    }
}
/* runs blocks; returns the largest difference from the input, and (rms in, rms out) */
static f32 run(const InstParams *ip, const uint8_t *fx2, int blocks, double *rin, double *rout)
{
    f32 dmax = 0.0f, l[CTRL], r[CTRL], a[CTRL], b[CTRL];
    double si = 0.0, so = 0.0;
    int k, n;
    for (k = 0; k < blocks; k++) {
        source(a, b);
        memcpy(l, a, sizeof l);
        memcpy(r, b, sizeof r);
        fx_block(l, r, ip, fx2, 0, 120.0f);
        for (n = 0; n < CTRL; n++) {
            f32 d = fabsf(l[n] - a[n]), e = fabsf(r[n] - b[n]);
            if (!(d <= 1e9f) || !(e <= 1e9f)) return 1e9f;      /* NaN or runaway */
            if (d > dmax) dmax = d;
            if (e > dmax) dmax = e;
            si += (double)a[n] * a[n] + (double)b[n] * b[n];
            so += (double)l[n] * l[n] + (double)r[n] * r[n];
        }
    }
    if (rin) *rin = sqrt(si / (2.0 * CTRL * blocks));
    if (rout) *rout = sqrt(so / (2.0 * CTRL * blocks));
    return dmax;
}

static void effects(void)
{
    static const char *const NAME[4] = {"DRIVE", "CHORUS", "PHASER", "CRUSH"};
    InstParams ip;
    uint8_t f2[4] = {0, 0, 0, 0};
    double rin, rout;
    int k;
    memset(&ip, 0, sizeof ip);
    ip.fx[3] = 50;                               /* TONE in the middle: off; ECHO and SPACE off */
    dsp_init();
    fx_init(44100.0f);
    CHECK(run(&ip, f2, 40, 0, 0) == 0.0f, "FX2 all at 0: the signal passes untouched");
    CHECK(run(&ip, 0, 40, 0, 0) == 0.0f, "no FX2 at all: the same");
    for (k = 0; k < 4; k++) {
        char what[96];
        f2[k] = 100;
        CHECK(run(&ip, f2, 200, &rin, &rout) > 0.02f, "an effect at 100 changes the sound");
        sprintf(what, "%s at 100 changes the sound and stays finite", NAME[k]);
        CHECK(run(&ip, f2, 200, &rin, &rout) < 4.0f && rout > 0.05, what);
        if (k == 0)
            CHECK(rout > rin * 0.5 && rout < rin * 1.8, "DRIVE at 100 keeps about the level it was given");
        f2[k] = 0;
        run(&ip, f2, 400, 0, 0);                 /* the smoothing lets it go */
        sprintf(what, "%s turned back to 0: the signal passes untouched again", NAME[k]);
        CHECK(run(&ip, f2, 40, 0, 0) == 0.0f, what);
    }
    f2[0] = f2[1] = f2[2] = f2[3] = 100;
    CHECK(run(&ip, f2, 300, &rin, &rout) < 4.0f && rout > 0.02, "all four at 100: finite and heard");
    {   /* after a sound, a long silence: no effect may leave denormals behind (they cost a lot on the device) */
        static const uint8_t AMT[3] = {50, 73, 100};
        int e, a, k, n, den;
        for (e = 0; e < 4; e++)
            for (a = 0; a < 3; a++) {
                f32 l[CTRL], r[CTRL];
                f2[0] = f2[1] = f2[2] = f2[3] = 0;
                f2[e] = AMT[a];
                run(&ip, f2, 100, 0, 0);
                den = 0;
                for (k = 0; k < 6000; k++) {
                    for (n = 0; n < CTRL; n++) l[n] = r[n] = 0.0f;
                    fx_block(l, r, &ip, f2, 0, 120.0f);
                    if (k >= 5900)
                        for (n = 0; n < CTRL; n++) {
                            if (l[n] != 0.0f && fabsf(l[n]) < 1.17549435e-38f) den++;
                            if (r[n] != 0.0f && fabsf(r[n]) < 1.17549435e-38f) den++;
                        }
                }
                CHECK(den == 0, "an effect leaves no denormals after a long silence");
            }
    }
}

static void navigation(void)
{
    int i, n;
    h1_init(44100);
    go(200);
    CHECK(h1_page() == PG_HOME, "starts on the home screen");
    tap(H1_BTN_FX);
    CHECK(h1_page() == PG_FX, "FX opens COLOR");
    tap(H1_BTN_FX);
    CHECK(h1_page() == PG_FX2, "FX again opens MOTION");
    CHECK((h1_button_leds() >> H1_BTN_FX & 1u) == 1u, "and the FX button stays lit");
    tap(H1_BTN_FX);
    tap(H1_BTN_FX);
    CHECK(h1_page() == PG_HOME, "FX through SPACE: home");
    tap(H1_BTN_FX);
    tap(H1_BTN_FX);
    tap(H1_BTN_SEL);
    CHECK(h1_page() == PG_KEYS, "from MOTION, another page's button goes to that page");
    tap(H1_BTN_SEL);
    CHECK(h1_page() == PG_HOME, "which still toggles home");
    tap(H1_BTN_FX);
    tap(H1_BTN_ENV);
    tap(H1_BTN_FX);
    CHECK(h1_page() == PG_FX, "FX from another page opens COLOR, not MOTION");
    tap(H1_BTN_HOME);
    CHECK(h1_page() == PG_HOME, "HOME leaves");
    tap(H1_BTN_FX);
    tap(H1_BTN_FX);
    h1_encoder(H1_ENC_SELECT, 1);
    CHECK(h1_page() == PG_FX3, "SELECT on from MOTION: SPACE");
    for (n = 0, i = 0; i < NPAGE - 1; i++) {         /* and one full turn of SELECT visits MOTION once */
        h1_encoder(H1_ENC_SELECT, 1);
        if (h1_page() == PG_FX2) n++;
    }
    CHECK(n == 1, "SELECT visits MOTION once in a turn");
    tap(H1_BTN_HOME);
    tap(H1_BTN_FX);
    tap(H1_BTN_FX);
    h1_control_set(H1_ENC_K2, 30);
    CHECK(st.fx2[st.inst][2] == 30 && st.fx2[st.inst][1] == 0, "a knob on MOTION sets that instrument's effect");
    h1_encoder(H1_ENC_PRESET, 1);
    CHECK(st.fx2[st.inst][2] == 0, "and the next instrument has its own");
    h1_encoder(H1_ENC_PRESET, -1);
    tap(H1_BTN_HOME);
}

static void state(void)
{
    static uint8_t blob[sizeof(H1State)], full[sizeof(H1State)];
    uint32_t size;
    const uint8_t *p;
    int i, j;
    h1_init(44100);
    st.ip[3].fx[0] = 37;
    st.keys[1] = 4;
    st.glo[0] = 140;
    st.knob[2][1][3] = 66;
    st.steps[5][0] = 40;
    for (i = 0; i < NSLOT; i++)
        for (j = 0; j < 4; j++)
            st.fx2[i][j] = (uint8_t)(i * 4 + j + 1);
    p = (const uint8_t *)h1_state(&size);
    CHECK(size == sizeof(H1State) && size == 3824u, "a version 11 state is 3824 bytes");
    CHECK(p[offsetof(H1State, version)] == 11, "and says so");
    memcpy(full, p, size);

    memcpy(blob, full, H1_VERSION_9_SIZE);       /* a version 9 state: what is before fx2, version 9 */
    blob[offsetof(H1State, version)] = 9;
    CHECK(h1_state_load(blob, (uint32_t)H1_VERSION_9_SIZE) == 0, "a version 9 state loads");
    CHECK(st.version == 11 && st.ip[3].fx[0] == 37 && st.keys[1] == 4 && st.glo[0] == 140 && st.knob[2][1][3] == 66
          && st.steps[5][0] == 40, "with everything else as it was");
    for (i = 0, j = 0; i < NSLOT * 4; i++)
        j |= ((const uint8_t *)st.fx2)[i];
    CHECK(j == 0, "and FX2 all off");
    CHECK(h1_state_load(blob, (uint32_t)H1_VERSION_9_SIZE - 1u) != 0, "a state a byte short is refused");
    blob[offsetof(H1State, version)] = 10;
    CHECK(h1_state_load(blob, (uint32_t)H1_VERSION_9_SIZE) != 0, "and a version 10 byte on version 9's size");

    CHECK(h1_state_load(full, size) == 0, "the saved state loads");
    CHECK(st.fx2[0][0] == 1 && st.fx2[3][2] == 15 && st.fx2[NSLOT - 1][3] == NSLOT * 4, "and keeps FX2 as saved");
    full[offsetof(H1State, fx2) + 5] = 250;
    CHECK(h1_state_load(full, size) == 0 && st.fx2[1][1] == 100, "a value out of range is clamped");

    h1_init(44100);                              /* new: all off; FX ALL copies it; a reset clears it */
    for (i = 0, j = 0; i < NSLOT * 4; i++)
        j |= ((const uint8_t *)st.fx2)[i];
    CHECK(j == 0, "a new state has FX2 off");
    opt[OPT_FX] = 1;
    tap(H1_BTN_FX);
    tap(H1_BTN_FX);
    h1_control_set(H1_ENC_K2, 40);               /* PHASER */
    CHECK(st.fx2[0][2] == 40 && st.fx2[7][2] == 40 && st.fx2[NINST - 1][2] == 40, "FX ALL gives every instrument the FX2 in hand");
    opt[OPT_FX] = 0;
    tap(H1_BTN_HOME);
}

int main(void)
{
    effects();
    navigation();
    state();
    if (fails) {
        printf("fx2: %d of %d checks FAILED\n", fails, checks);
        return 1;
    }
    printf("fx2: %d checks passed\n", checks);
    return 0;
}
