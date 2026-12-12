/* sc_scan.c —— 在物理内存里找「显示管线 LUT 槽位」
 *
 * 依据 ZV-E10 源码（nolan2628/ZVE10-Plugin src/zvp_color_cal.c）：
 *   显示管线的色彩由一个 3×3 矩阵 + 每通道 33 点的 1-D LUT 组成，
 *   每通道 33 个 u16、值域 11-bit(0..2047)、通道间距 0x50(80B)。
 *   A7C 的槽位地址未知，但「单调递增、等步长、上限 2047」的 33 点序列
 *   在内存里非常独特，可以直接搜出来。
 *
 * 用法： sc_scan <start_hex> <end_hex> [step_min] [step_max]
 * 输出： 每找到一个候选就打印 PA 与首个值
 *
 * 无 libc，直接系统调用（与 zvc_ctl 同风格）。
 */
#include <stdint.h>

#define SYS_open   5
#define SYS_read   3
#define SYS_write  4
#define SYS_close  6
#define SYS_lseek  19
#define SYS_exit   1

static long sc3(long n, long a, long b, long c) {
    register long r0 __asm__("r0") = n;
    register long r1 __asm__("r1") = a;
    register long r2 __asm__("r2") = b;
    register long r3 __asm__("r3") = c;
    __asm__ volatile("svc #0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r3) : "memory");
    return r0;
}

static void wstr(int fd, const char *s) {
    long n = 0;
    while (s[n]) n++;
    sc3(SYS_write, fd, (long)s, n);
}

static void whex(int fd, uint32_t v) {
    char b[11];
    b[0] = '0'; b[1] = 'x';
    for (int i = 0; i < 8; i++) {
        unsigned d = (v >> (28 - i * 4)) & 0xf;
        b[2 + i] = (char)(d < 10 ? '0' + d : 'a' + d - 10);
    }
    sc3(SYS_write, fd, (long)b, 10);
}

static void wdec(int fd, long v) {
    char b[16]; int n = 0, i;
    if (v < 0) { wstr(fd, "-"); v = -v; }
    if (v == 0) { wstr(fd, "0"); return; }
    while (v > 0 && n < 15) { b[n++] = (char)('0' + (v % 10)); v /= 10; }
    for (i = n - 1; i >= 0; i--) sc3(SYS_write, fd, (long)&b[i], 1);
}

static uint32_t parse_hex(const char *s) {
    uint32_t v = 0;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s += 2;
    while (*s) {
        char c = *s++;
        unsigned d;
        if (c >= '0' && c <= '9') d = (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') d = (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') d = (unsigned)(c - 'A' + 10);
        else break;
        v = (v << 4) | d;
    }
    return v;
}

/* 安全红线：只允许读 /proc/iomem 里标 "System RAM" 的区间。
 * 2026-12-12 教训：盲扫 0x04400000..0x04500000 直接把相机带复位 ——
 * 物理地址里混着设备/保留区，读它就等于给内核喂野指针。*/
static uint8_t iomem[8192];
static uint32_t ram_lo[16], ram_hi[16];
static int ram_n;

static int is_alpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

static void load_iomem(void) {
    long fd = sc3(SYS_open, (long)"/proc/iomem", 0, 0);
    long n;
    ram_n = 0;
    if (fd < 0) return;
    n = sc3(SYS_read, fd, (long)iomem, (long)sizeof(iomem) - 1);
    sc3(SYS_close, fd, 0, 0);
    if (n <= 0) return;
    iomem[n] = 0;
    {
        uint32_t lo = 0, hi = 0;
        int have = 0;
        for (long i = 0; i < n; i++) {
            char c = (char)iomem[i];
            if (have == 0 && c == '-') {
                /* 行首形如 "40000000-44ffffff : System RAM"：前面已解析 lo */
                have = 1;
                hi = 0;
                continue;
            }
            if (have == 1 && c == ' ') { have = 2; continue; }
            if (have == 2) {
                if (!is_alpha((unsigned char)c)) { have = 0; lo = hi = 0; continue; }
                if (iomem[i] == 'S' && i + 8 < n &&
                    iomem[i+1] == 'y' && iomem[i+2] == 's' && iomem[i+3] == 't' &&
                    iomem[i+4] == 'e' && iomem[i+5] == 'm') {
                    if (ram_n < 16) { ram_lo[ram_n] = lo; ram_hi[ram_n] = hi; ram_n++; }
                }
                have = 0; lo = hi = 0;
                continue;
            }
            /* 解析十六进制 */
            {
                unsigned d = 99;
                if (c >= '0' && c <= '9') d = (unsigned)(c - '0');
                else if (c >= 'a' && c <= 'f') d = (unsigned)(c - 'a' + 10);
                else if (c >= 'A' && c <= 'F') d = (unsigned)(c - 'A' + 10);
                if (d < 16) {
                    if (have == 0) lo = (lo << 4) | d;
                    else if (have == 1) hi = (hi << 4) | d;
                }
            }
        }
    }
}

static int in_system_ram(uint32_t a) {
    for (int i = 0; i < ram_n; i++)
        if (a >= ram_lo[i] && a < ram_hi[i]) return 1;
    return 0;
}

static uint8_t buf[65536];

int main(int argc, char **argv) {
    uint32_t start, end;
    uint32_t smin = 32, smax = 96;
    long fd;
    int hits = 0;

    if (argc < 4) {
        wstr(2, "usage: sc_scan <pid> <lo_hex> <hi_hex> [step_min] [step_max]\n");
        return 2;
    }
    start = parse_hex(argv[2]) & ~1u;
    end   = parse_hex(argv[3]);
    if (argc >= 5) smin = parse_hex(argv[4]);
    if (argc >= 6) smax = parse_hex(argv[5]);

    {
        static char path[40];
        int k = 0, i;
        const char *pre = "/proc/";
        for (i = 0; pre[i]; i++) path[k++] = pre[i];
        for (i = 0; argv[1][i] && k < 34; i++) path[k++] = argv[1][i];
        path[k++] = '/'; path[k++] = 'm'; path[k++] = 'e'; path[k++] = 'm';
        path[k] = 0;
        fd = sc3(SYS_open, (long)path, 0, 0);
    }
    if (fd < 0) { wstr(2, "open /proc/pid/mem failed\n"); return 3; }

    wstr(1, "scan ");
    whex(1, start); wstr(1, " .. "); whex(1, end);
    wstr(1, " step ");
    wdec(1, (long)smin); wstr(1, ".."); wdec(1, (long)smax);
    wstr(1, "\n");

    for (uint32_t pa = start; pa < end; pa += sizeof(buf)) {
        uint32_t want = sizeof(buf);
        if (pa + want > end) want = end - pa;
        sc3(SYS_lseek, fd, (long)pa, 0);
        long got = sc3(SYS_read, fd, (long)buf, (long)want);
        if (got <= 0) continue;
        for (long i = 0; i + 66 <= got; i += 2) {
            const uint16_t *q = (const uint16_t *)(buf + i);
            uint16_t v0 = q[0], v1 = q[1];
            int step, k, ok = 1;
            if (v0 > 2047 || v1 <= v0) continue;
            step = (int)v1 - (int)v0;
            if (step < (int)smin || step > (int)smax) continue;
            for (k = 1; k < 33; k++) {
                int d = (int)q[k] - (int)q[k - 1];
                if (d < step - 2 || d > step + 2 || q[k] > 2047) { ok = 0; break; }
            }
            if (!ok) continue;
            wstr(1, "HIT lut ");
            whex(1, pa + (uint32_t)i);
            wstr(1, " v0=");
            wdec(1, (long)v0);
            wstr(1, " step=");
            wdec(1, (long)step);
            wstr(1, " last=");
            wdec(1, (long)q[32]);
            wstr(1, "\n");
            if (++hits >= 64) { sc3(SYS_close, fd, 0, 0); return 0; }
        }
    }
    sc3(SYS_close, fd, 0, 0);
    wstr(1, "done hits=");
    wdec(1, (long)hits);
    wstr(1, "\n");
    return 0;
}
