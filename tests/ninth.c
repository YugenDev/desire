/* CURRENTS's ninth algorithm, DEADBT, and what it took: an instrument may have nine algorithms, so a part
 * (an instrument and its algorithm, what a recorded note remembers) is counted, not packed in bits, the
 * state is version 9 and a loop saved is version 2. Run by tests/run_tests.sh: the core alone.
 *
 *   ALGORITHM     CURRENTS turns through nine, every other instrument through eight
 *   DEADBT        sounds, about as loud as CURRENTS's other algorithms
 *   version 8     a 0.2.2 state loads: its knobs, its steps' and layers' parts read the old way
 *   slots         a version 9 state saved with fewer instruments: the ones after come up as new
 *   loop v1       a 0.2.2 loop loads, its notes' parts read the old way
 *   round trip    DEADBT, its knobs and a loop played on it come back from a save */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"

#define OLD_PART(inst, algo) ((uint8_t)(0x80u | ((uint32_t)(inst) << 3) | ((uint32_t)(algo) & 7u)))
#define CURRENTS 9

static uint32_t ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static double energy;
static int32_t peak;
static void go(int msec)
{
    static int32_t out[512];
    int blocks = msec * 441 / 2560 + 1, i, j;
    for (i = 0; i < blocks; i++) {
        h1_render(out, 256);
        for (j = 0; j < 512; j += 2) {
            int32_t s = out[j], a = s < 0 ? -s : s;
            energy += (double)s * (double)s;
            if (a > peak) peak = a;
        }
        if (i % 3 == 0)
            h1_frame(ms += 17);
    }
}
static void tap(int b) { h1_button(b, 1); go(40); h1_button(b, 0); go(40); }
static void to(int inst, int algo) { h1_control_set(H1_ENC_PRESET, inst); h1_control_set(H1_ENC_ALGO, algo); }

static double phrase(int algo)                   /* the same notes on one of CURRENTS's algorithms: how loud */
{
    int k;
    h1_init(44100);
    to(CURRENTS, algo);
    go(200);
    energy = 0.0;
    peak = 0;
    for (k = 0; k < 4; k++) {
        h1_key(5 + k * 3, 1);
        go(350);
        h1_key(5 + k * 3, 0);
        go(80);
    }
    return energy;
}

static uint8_t blob[4096], lblob[H1_LOOP_MAX];

int main(void)
{
    const uint8_t *p;
    uint32_t size, lsize;
    int i, a;
    double e[NALGO], lo = 1e300, hi = 0.0;

    /* ---- ALGORITHM ---- */
    h1_init(44100);
    CHECK(NALGOS(CURRENTS) == 9 && !strcmp(insts[CURRENTS]->algo[8], "DEADBT"), "CURRENTS has nine algorithms, the ninth DEADBT");
    for (i = 0; i < NINST; i++)
        if (i != CURRENTS)
            CHECK(NALGOS(i) == 8, "every other instrument has eight");
    to(CURRENTS, 7);
    h1_encoder(H1_ENC_ALGO, 1);
    CHECK(h1_algorithm() == 8, "on CURRENTS ALGORITHM turns on from ELEPHNT to DEADBT");
    h1_encoder(H1_ENC_ALGO, 1);
    CHECK(h1_algorithm() == 0, "and from DEADBT round to LETIT");
    to(2, 7);
    h1_encoder(H1_ENC_ALGO, 1);
    CHECK(h1_algorithm() == 0, "on another instrument it goes round after the eighth");
    h1_control_set(H1_ENC_ALGO, 8);
    CHECK(h1_algorithm() == 7, "and cannot be set to a ninth");
    CHECK(1u + 15u * NALGO + 8u <= 255u && PART_INST(PART(13, 8)) == 13 && PART_ALGO(PART(13, 8)) == 8 && !PART_SOME(0),
          "a part fits sixteen instruments of nine in a byte, and 0 is none");
    CHECK(!part_ok(PART(2, 8)) && part_ok(PART(CURRENTS, 8)), "a ninth algorithm is a part only where there is one");

    /* ---- DEADBT sounds, as loud as the rest ---- */
    for (a = 0; a < NALGO; a++) {
        e[a] = phrase(a);
        if (a == 8)
            continue;
        if (e[a] < lo) lo = e[a];
        if (e[a] > hi) hi = e[a];
    }
    CHECK(peak > 400000, "DEADBT is heard");
    CHECK(e[8] > lo * 0.5 && e[8] < hi * 2.0, "and sits among CURRENTS's others, within 3 dB of their range");

    /* ---- a version 8 state (0.2.2): fourteen instruments of eight algorithms, its parts in bits ---- */
    h1_init(44100);
    to(CURRENTS, 3);
    h1_midi(0xB0, 20, 127);                      /* GROWL's first knob, as saved */
    p = (const uint8_t *)h1_state(&size);
    memset(blob, 0xAA, sizeof blob);
    {
        const H1State *c = (const H1State *)(const void *)p;
        H1Old *o = (H1Old *)(void *)blob;        /* (the host does not mind: the device never does this) */
        memcpy(blob, p, offsetof(H1Old, ip));
        memcpy(o->ip, c->ip, sizeof o->ip);
        memcpy(o->ink, c->ink, sizeof o->ink);
        memcpy(o->steps, c->steps, sizeof o->steps);
        memset(o->step_part, 0, sizeof o->step_part);
        for (i = 0; i < (int)H1_OLD_NINST; i++)
            memcpy(o->knob[i], c->knob[i], sizeof o->knob[i]);
        memcpy(o->step_vel, c->step_vel, sizeof o->step_vel);
        memcpy(o->step_lay, c->step_lay, sizeof o->step_lay);
        memcpy(o->layer, c->layer, sizeof o->layer);
        o->version = 8;
        o->step_part[5][0] = OLD_PART(4, 6);
        o->steps[5][0] = 61;
        o->layer[2].part = OLD_PART(CURRENTS, 3);
        o->knob[13][7][2] = 42;                  /* the last of the fourteen's last knob table entry */
    }
    h1_init(44100);
    st.knob[14][1][0] = 7;                       /* (a slot past the fourteen: what is there now must not show through) */
    CHECK(h1_state_load(blob, (uint32_t)H1_VERSION_8_SIZE) == 0, "a version 8 state loads");
    CHECK(h1_instrument() == CURRENTS && h1_algorithm() == 3, "with what it held");
    CHECK(KNOBS(CURRENTS, 3)[0] == 100, "its knobs kept");
    CHECK(st.step_part[5][0] == PART(4, 6), "a step's part read the old way");
    CHECK(st.layer[2].part == PART(CURRENTS, 3), "a layer's part read the old way");
    CHECK(!memcmp(st.knob[CURRENTS][8], insts[CURRENTS]->def.knob0, 4), "DEADBT's knobs as new");
    CHECK(st.knob[13][7][2] == 42, "the knob table read across, instrument by instrument");
    CHECK(st.knob[14][1][0] == (NINST > 14 ? insts[NINST > 14 ? 14 : 0]->def.knob0[0] : 0) && st.ninst == NINST,
          "the slot past the fourteen as new (or empty), and the count saved");
    for (i = 0; i < NLAYER; i++)
        if (i != 2)
            CHECK(st.layer[i].part == 0 || part_ok(st.layer[i].part), "every other layer empty or a real part");

    /* ---- a loop saved by 0.2.2 (version 1): its parts read the old way ---- */
    h1_init(44100);
    to(CURRENTS, 3);
    tap(H1_BTN_REC);
    h1_key(7, 1); go(150); h1_key(7, 0); go(150);
    tap(H1_BTN_REC);
    go(300);
    tap(H1_BTN_PLAY);
    go(100);
    p = (const uint8_t *)h1_loop(&lsize);
    CHECK(lsize > 12u && p[4] == 2, "a loop is saved as version 2");
    memcpy(lblob, p, lsize);
    for (i = 12; i + 8 <= (int)lsize; i += 8)
        if (lblob[i + 4] == PART(CURRENTS, 3))
            lblob[i + 4] = OLD_PART(CURRENTS, 3);
    lblob[4] = 1;
    h1_init(44100);
    CHECK(h1_loop_load(lblob, lsize) == 0, "a version 1 loop loads");
    p = (const uint8_t *)h1_loop(&lsize);
    {
        int n = 0, ok = 1;
        for (i = 12; i + 8 <= (int)lsize; i += 8, n++)
            ok &= p[i + 4] == PART(CURRENTS, 3) || p[i + 4] == 0;
        CHECK(n > 0 && ok, "its notes' parts read the old way");
    }

    /* ---- DEADBT saved and back ---- */
    h1_init(44100);
    to(CURRENTS, 8);
    h1_midi(0xB0, 21, 127);                      /* HEAT */
    tap(H1_BTN_REC);
    h1_key(9, 1); go(150); h1_key(9, 0); go(150);
    tap(H1_BTN_REC);
    go(300);
    tap(H1_BTN_PLAY);
    go(100);
    p = (const uint8_t *)h1_state(&size);
    CHECK(size == sizeof(H1State), "the state is version 10's size");
    memcpy(blob, p, size);
    p = (const uint8_t *)h1_loop(&lsize);
    memcpy(lblob, p, lsize);
    h1_init(44100);
    CHECK(h1_state_load(blob + 0, size) == 0 && h1_loop_load(lblob, lsize) == 0, "both load again");
    CHECK(h1_instrument() == CURRENTS && h1_algorithm() == 8 && st.knob[CURRENTS][8][1] == 100, "on DEADBT, its knobs where they were");
    p = (const uint8_t *)h1_loop(&lsize);
    {
        int n = 0, ok = 1;
        for (i = 12; i + 8 <= (int)lsize; i += 8, n++)
            ok &= p[i + 4] == PART(CURRENTS, 8) || p[i + 4] == 0;
        CHECK(n > 0 && ok, "and the loop's notes still on DEADBT");
    }
    energy = 0.0;
    tap(H1_BTN_PLAY);
    go(1500);
    CHECK(energy > 0.0, "and it plays");

    /* ---- a version 9 state saved with fewer instruments than there are now (as a 0.3.0 state will be once
     * instruments are added): the ones after come up as new, the rest as saved ---- */
    h1_init(44100);
    to(12, 2);
    h1_midi(0xB0, 21, 0);
    to(11, 4);
    h1_midi(0xB0, 22, 0);
    memcpy(blob, h1_state(&size), size);
    CHECK(size == 3740u, "a version 10 state is 3740 bytes: version 9's 3656 and the FX2 table");   /* (was 3656 at version 9) */
    ((H1State *)(void *)blob)->ninst = 12;
    h1_init(44100);
    CHECK(h1_state_load(blob, size) == 0, "it loads");
    CHECK(st.knob[11][4][2] == 0 && h1_instrument() == 11 && h1_algorithm() == 4, "the twelve as saved");
    CHECK(st.ip[12].algo == 0 && !memcmp(st.knob[12][2], insts[12]->def.knob0, 4) && st.ink[12][0] == insts[12]->ink[0],
          "the thirteenth as new");
    CHECK(st.ninst == NINST, "and the count is now's");

    printf("ninth: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
