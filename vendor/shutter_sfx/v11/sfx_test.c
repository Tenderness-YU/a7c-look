/* 独立测试：sfx_test <-- 只在本进程里跑音频初始化，崩了不影响相机 */
#define SFX_STANDALONE 1
#include "shutter_sfx.c"

static void out(const char *s) { int n = 0; while (s[n]) n++; sc3(SYS_write, 1, (long)s, n); }

int sfx_test_main(void)
{
    out("== sfx standalone test ==\n");
    int rc = sfx_init();
    out("init rc="); loghex((uint32_t)rc);
    if (rc == 0) {
        out("play...\n");
        int pr = sfx_play(1);
        out("play rc="); loghex((uint32_t)pr);
    }
    return 0;
}

__attribute__((naked)) void _start(void) {
    __asm__ volatile(
        "mov r0, #0\n"
        "bl sfx_test_main\n"
        "mov r7, #1\n"
        "svc #0\n");
}
