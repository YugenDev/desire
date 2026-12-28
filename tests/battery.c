/* desire: every instrument shows the FM-1's battery in its own picture. The port says what plat_battery
 * reads (h1_battery: -1 not read, 0..3 bars, 4 on USB power); a picture drawn at a full battery, an empty one
 * and on USB power must differ, with everything else the same (same input, same time, same random numbers). */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"

static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

#define FB (240 * 240)                   /* (h1_framebuffer: one intensity a pixel) */
static uint8_t a[FB], b[FB], c[FB], d[FB];

static void draw(int inst, int level, uint8_t *out)
{
    static int32_t buf[512];
    uint32_t ms = 0;
    int i;
    h1_init(44100);
    h1_battery(level);
    h1_control_set(H1_ENC_PRESET, inst);
    for (i = 0; i < 1400; i++) {                 /* past the splash (BOOT_LEN 3.2 s) and the name: about ten seconds */
        h1_render(buf, 256);
        if (i % 3 == 0)
            h1_frame(ms += 17);
    }
    h1_battery(level);
    for (i = 0; i < 120; i++) {                  /* a level that came after the start eases in too */
        h1_render(buf, 256);
        if (i % 3 == 0)
            h1_frame(ms += 17);
    }
    memcpy(out, h1_framebuffer(), FB);
}

/* each picture from a fresh process: some keep their own state from one start to the next, as on the FM-1 */
static void shot(int inst, int level, uint8_t *out)
{
    int fd[2], got = 0, n, st;
    pid_t pid;
    if (pipe(fd)) { perror("pipe"); _exit(2); }
    pid = fork();
    if (pid == 0) {
        static uint8_t tmp[FB];
        int off = 0;
        close(fd[0]);
        draw(inst, level, tmp);
        while (off < FB && (n = (int)write(fd[1], tmp + off, (size_t)(FB - off))) > 0) off += n;
        _exit(0);
    }
    close(fd[1]);
    while (got < FB && (n = (int)read(fd[0], out + got, (size_t)(FB - got))) > 0) got += n;
    close(fd[0]);
    waitpid(pid, &st, 0);
    if (got != FB) { printf("battery: a picture did not come back\n"); _exit(2); }
}

int main(void)
{
    int i;
    char what[96];
    for (i = 0; i < NINST; i++) {
        shot(i, 3, a);
        shot(i, 3, d);
        sprintf(what, "%s: the same battery draws the same picture", insts[i]->name);
        CHECK(!memcmp(a, d, FB), what);
        shot(i, 0, b);
        sprintf(what, "%s: an empty battery looks unlike a full one", insts[i]->name);
        CHECK(memcmp(a, b, FB) != 0, what);
        shot(i, 4, c);
        sprintf(what, "%s: on USB power looks unlike a full battery", insts[i]->name);
        CHECK(memcmp(a, c, FB) != 0, what);
    }
    if (fails) {
        printf("battery: %d of %d checks FAILED\n", fails, checks);
        return 1;
    }
    printf("battery: %d checks passed\n", checks);
    return 0;
}
