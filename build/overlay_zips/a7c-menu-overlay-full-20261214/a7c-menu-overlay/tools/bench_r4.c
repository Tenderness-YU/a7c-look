/* 临时基准：测量 my_menu_render 单帧耗时（判断 perf 循环是慢还是死循环） */
#include "my_menu.h"
#include <stdio.h>
#include <time.h>

static unsigned char fb[MM_FB_W * MM_FB_H * 3];

int main(void)
{
    my_menu_state_t s;
    struct timespec t0, t1;
    double dt, total = 0;
    int p, it;

    my_menu_init(&s);
    s.mode = MM_MODE_ADD_PICKER;
    for (p = 1; p <= 54; p += 9) {
        s.page = p; s.cat = 0; s.row = 0;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        for (it = 0; it < 5; ++it) my_menu_render(&s, fb);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        dt = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6;
        printf("page %2d: %.1f ms/render\n", p, dt / 5);
        total += dt / 5;
    }
    printf("avg %.1f ms/render -> 5400 renders ~= %.1f min\n",
           total / 6, total / 6 * 5400 / 60000.0);
    return 0;
}
