/* 临时基准2：逐页扫 54 页 + my_menu_stats，定位死循环页 */
#include "my_menu.h"
#include <stdio.h>
#include <time.h>

static unsigned char fb[MM_FB_W * MM_FB_H * 3];

int main(void)
{
    my_menu_state_t s;
    my_menu_stats_t st;
    struct timespec t0, t1;
    double dt;
    int p;

    my_menu_init(&s);
    s.mode = MM_MODE_ADD_PICKER;
    for (p = 1; p <= 54; ++p) {
        s.page = p; s.cat = 0; s.row = 0;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        my_menu_render(&s, fb);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        dt = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
        printf("page %2d: %.2f ms\n", p, dt);
        fflush(stdout);
    }
    printf("all pages rendered; calling my_menu_stats...\n");
    fflush(stdout);
    my_menu_stats(&s, &st);
    printf("stats ok: candidates=%u pages=%u\n", st.candidate_count, st.page_count);
    return 0;
}
