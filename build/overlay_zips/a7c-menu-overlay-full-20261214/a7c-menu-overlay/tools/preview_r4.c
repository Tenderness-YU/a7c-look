/* tools/preview_r4.c — R4「我的菜单强化」独立宿主预览驱动（自己的 main）
 * 工程: a7c-menu-overlay（批2 R4）
 * 产出: evidence/host-preview-r4/（*.ppm + states.log + perf.txt + my_menu_settings.txt）
 *       PPM→PNG 由 tools/ppm2png.py 完成（Windows python + Pillow）。
 *
 * 编译（WSL gcc；不进 build.sh，由 lead 集成期决定是否并线）：
 *   wsl -e bash -lc "cd /mnt/c/Users/周珏/Documents/kimi/workspace/a7c-menu-overlay && \
 *     gcc -O2 -std=gnu99 -Wall -Isrc -o /tmp/preview_r4 tools/preview_r4.c src/my_menu.c"
 * 运行：
 *   wsl -e bash -lc "cd /mnt/c/Users/周珏/Documents/kimi/workspace/a7c-menu-overlay && \
 *     /tmp/preview_r4 evidence/host-preview-r4"
 *
 * 本文件为【宿主侧】驱动，可用 stdio/clock/文件 IO；src/my_menu.c/.h 保持 freestanding。
 * 时钟仅在本文件采样（now_ms），经 my_menu_render_timed 的 t_begin/t_end 入参交给模块记账。
 */
#include "my_menu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static unsigned char fb[MM_FB_W * MM_FB_H * 3];
static FILE *logf;

static unsigned now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned)(ts.tv_sec * 1000u + (unsigned)(ts.tv_nsec / 1000000));
}

/* ---- mm_persist 宿主实现：写 evidence 目录 my_menu_settings.txt（预览证据；实机走原厂设置存储） ---- */
static char g_outdir[512];

static int persist_to_file(void *ctx, const my_menu_state_t *s)
{
    char path[600];
    FILE *f;
    int t, k;
    (void)ctx;
    snprintf(path, sizeof path, "%s/my_menu_settings.txt", g_outdir);
    f = fopen(path, "w");
    if (!f) return -1;
    fprintf(f, "# my_menu settings snapshot (host preview evidence)\n");
    fprintf(f, "# NOTE: 实机落盘走【原厂设置存储】通道，不自造格式；本文件仅为宿主预览证据。\n");
    fprintf(f, "show_from_my_menu=%d\n", s->show_from_my_menu);
    for (t = 0; t < MM_TAB_COUNT; ++t) {
        fprintf(f, "tab%d_count=%d\n", t, s->item_count[t]);
        for (k = 0; k < s->item_count[t]; ++k)
            fprintf(f, "tab%d_item%d=%s\n", t, k + 1,
                    s->items[t][k].name ? s->items[t][k].name : "");
    }
    fclose(f);
    return 0;
}

static void save_ppm(const char *name, const my_menu_state_t *s)
{
    char path[600];
    FILE *f;
    unsigned t0 = now_ms(), t1;
    my_menu_render(s, fb);
    t1 = now_ms();
    my_menu_perf_record(t0, t1);
    snprintf(path, sizeof path, "%s/%s.ppm", g_outdir, name);
    f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fprintf(f, "P6\n%d %d\n255\n", MM_FB_W, MM_FB_H);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
    fprintf(logf,
            "SHOT %s | mode=%d tab=%d page=%d(%d/54) cat=%d row=%d list_sel=%d pos=%d items=%d/%d show=%d | %s\n",
            name, (int)s->mode, s->tab, s->page, s->page, s->cat, s->row, s->list_sel,
            s->pos_sel, s->item_count[0], s->item_count[1], s->show_from_my_menu,
            s->last_event);
    fflush(logf);
}

static void act_log(const char *what, const my_menu_state_t *s)
{
    fprintf(logf, "ACT %s -> %s\n", what, s->last_event);
    fflush(logf);
}

static void read_vmhwm(char *out, size_t cap)
{
    FILE *f = fopen("/proc/self/status", "r");
    char line[256];
    snprintf(out, cap, "n/a");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        if (strncmp(line, "VmHWM:", 6) == 0) {
            char *p = line + 6;
            while (*p == ' ' || *p == '\t') ++p;
            snprintf(out, cap, "%s", p);
            break;
        }
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    my_menu_state_t s;
    char path[600], vmhwm[320];
    const char *dir = argc > 1 ? argv[1] : "evidence/host-preview-r4";
    FILE *pf;
    int p, it;
    my_menu_stats_t st;

    snprintf(g_outdir, sizeof g_outdir, "%s", dir);
    snprintf(path, sizeof path, "%s/states.log", dir);
    logf = fopen(path, "w");
    if (!logf) { perror(path); return 1; }

    mm_persist_set_hook(persist_to_file, 0);
    mm_node_bind(mm_node_api_mock(), 0);
    my_menu_init(&s);
    act_log("my_menu_init", &s);

    /* ---------- r4-1 选择器第 1 页（对照 217） ---------- */
    my_menu_tap(&s, 300, 69);                 /* LIST 行0「添加项目」 */
    act_log("mm_tap 300 69 (添加项目)", &s);
    save_ppm("r4-1-picker-p1", &s);

    /* ---------- r4-2 翻页 1/54 -> 2/54（页码联动） ---------- */
    my_menu_page_next(&s);
    act_log("mm_page next", &s);
    save_ppm("r4-2-picker-p2", &s);

    /* ---------- r4-3 选择位置（对照 277） ----------
     * r4-3a：空列表添加第 1 项 -> POSITION（6 占位全在，页码 1/6）
     * r4-3b：添加第 2 项 -> POSITION（页码 2/6、焦点行 2 —— 与 277 页码/焦点一致）
     * 注意：右栏点击 x 须 >= 370（分割 x=370；x<370 为左分类栏） */
    my_menu_tap(&s, 500, 125);                /* 右栏行 2 选中 */
    act_log("mm_tap 500 125 (row2 select)", &s);
    my_menu_tap(&s, 500, 125);                /* 再击选中行 = 单击即入 -> add */
    act_log("mm_tap 500 125 (row2 enter)", &s);
    save_ppm("r4-3a-position-first", &s);
    my_menu_tap(&s, 300, 72);                 /* 位置行 1 -> move -> LIST */
    act_log("mm_tap 300 72 (pos1 move)", &s);
    my_menu_tap(&s, 300, 69);                 /* 添加项目 -> picker */
    act_log("mm_tap 300 69 (添加项目)", &s);
    my_menu_tap(&s, 500, 72);                 /* 右栏行 1 即选即入 -> add#2 */
    act_log("mm_tap 500 72 (row1 enter)", &s);
    save_ppm("r4-3b-position-second", &s);

    /* ---------- r4-4 从我的菜单显示 开关（对照 18） ---------- */
    my_menu_tap(&s, 300, 125);                /* 位置行 2 -> move#2 -> LIST */
    act_log("mm_tap 300 125 (pos2 move)", &s);
    my_menu_tap(&s, 300, 175);                /* LIST 行2「从我的菜单显示」 */
    act_log("mm_tap 300 175 (从我的菜单显示)", &s);
    save_ppm("r4-4a-settings-on", &s);
    my_menu_toggle(&s);
    act_log("mm_toggle", &s);
    save_ppm("r4-4b-settings-off", &s);
    mm_persist(&s);
    fprintf(logf, "PERSIST mm_persist -> %s/my_menu_settings.txt\n", g_outdir);

    /* ---------- r4-5 我的菜单 / 我的菜单 2 双页签切换 ---------- */
    my_menu_tap(&s, 527, 438);                /* 弹窗 MENU 返回按钮 */
    act_log("mm_tap 527 438 (dialog MENU back)", &s);
    save_ppm("r4-5a-mytab1", &s);
    my_menu_set_tab(&s, 1);
    act_log("mm_tab 1", &s);
    save_ppm("r4-5b-mytab2", &s);
    my_menu_set_tab(&s, 0);
    act_log("mm_tab 0", &s);

    /* ---------- 54 页全量分页渲染性能自检 ---------- */
    my_menu_stats(&s, &st);
    pf = fopen((snprintf(path, sizeof path, "%s/perf.txt", dir), path), "w");
    if (!pf) { perror(path); return 1; }
    fprintf(pf, "R4 性能自检：54 页全量分页渲染 x 100 遍（my_menu_render + my_menu_perf_record(t0,t1)，now_ms 入参差值记账）\n");
    fprintf(pf, "环境: WSL gcc -O2 宿主（QEMU/实机数字由 lead 集成期回填）\n");
    fprintf(pf, "rows_per_page=%d pages=%d candidates=%d\n\n", st.rows_per_page, st.page_count, st.candidate_count);
    fprintf(pf, "%-6s %-10s %-10s %-10s\n", "page", "min_ms", "avg_ms", "max_ms");
    {
        double gmin = 1e9, gmax = 0, gsum = 0;
        for (p = 1; p <= MM_PAGE_COUNT; ++p) {
            unsigned mn = ~0u, mx = 0;
            unsigned long long sum = 0;
            s.mode = MM_MODE_ADD_PICKER;
            s.page = p;
            s.cat = 0;
            s.row = 0;
            for (it = 0; it < 100; ++it) {
                unsigned t0 = now_ms(), t1, dt;
                my_menu_render(&s, fb);
                t1 = now_ms();
                my_menu_perf_record(t0, t1);
                dt = t1 - t0;
                if (dt < mn) mn = dt;
                if (dt > mx) mx = dt;
                sum += dt;
            }
            fprintf(pf, "%-6d %-10u %-10.2f %-10u\n", p, mn, sum / 100.0, mx);
            fflush(pf);
            fprintf(stderr, "perf page %d/54 done\n", p);
            if ((double)mn < gmin) gmin = (double)mn;
            if ((double)mx > gmax) gmax = (double)mx;
            gsum += sum / 100.0;
        }
        fprintf(pf, "\noverall(54 pages): min=%.2f avg=%.2f max=%.2f ms\n",
                gmin, gsum / MM_PAGE_COUNT, gmax);
    }
    read_vmhwm(vmhwm, sizeof vmhwm);
    fprintf(pf, "\n进程内存峰值: VmHWM=%s", vmhwm);
    fprintf(pf, "\nmy_menu_stats(): candidates=%u pages=%u rows/page=%u cats=%u items=%u/%u\n",
            st.candidate_count, st.page_count, st.rows_per_page, st.cat_count, st.items[0], st.items[1]);
    fprintf(pf, "模块自记账内存: candidates=%uB strings=%uB state=%uB (静态合计含帧缓冲 %uB)\n",
            st.mem_candidates, st.mem_strings, st.mem_state, st.mem_static_total);
    fprintf(pf, "模块性能记账: calls=%u min=%u avg=%.2f max=%u ms\n",
            my_menu_perf()->calls, my_menu_perf()->min_ms,
            my_menu_perf()->calls ? my_menu_perf()->total_ms * 1.0 / my_menu_perf()->calls : 0.0,
            my_menu_perf()->max_ms);
    fclose(pf);

    fprintf(logf, "STATS candidates=%u pages=%u rows=%u items=%d/%d show=%d ev_total=%u\n",
            st.candidate_count, st.page_count, st.rows_per_page,
            s.item_count[0], s.item_count[1], s.show_from_my_menu, s.ev_total);
    fclose(logf);
    printf("preview_r4: done -> %s\n", dir);
    return 0;
}
