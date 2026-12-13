/* mod_support.c — SMOD v2 freestanding 运行时最小支撑（无 libc 链接）
 * memcpy/memset/memmove + ARM __aeabi_{i,u}div(mod)（手写二进制长除法，除数0按1处理 fail-closed）。
 */
#include <stddef.h>
#include <stdint.h>

void *memcpy(void *dst, const void *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    while (n--) *d++ = *s++;
    return dst;
}

void *memset(void *dst, int c, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    while (n--) *d++ = (unsigned char)c;
    return dst;
}

void *memmove(void *dst, const void *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    if (d < s) {
        while (n--) *d++ = *s++;
    } else if (d > s) {
        d += n; s += n;
        while (n--) *--d = *--s;
    }
    return dst;
}

static uint32_t udivmod32(uint32_t n, uint32_t d, uint32_t *rem)
{
    uint32_t q = 0, r = 0;
    int i;
    if (d == 0) { d = 1; }      /* fail-closed：除零按 1（ARM 约定由调用方避免） */
    for (i = 31; i >= 0; --i) {
        r = (r << 1) | ((n >> i) & 1u);
        if (r >= d) { r -= d; q |= 1u << i; }
    }
    if (rem) *rem = r;
    return q;
}

typedef struct { int quot, rem; } qr_t;

int __aeabi_idiv(int a, int b)
{
    int sign = ((a < 0) ^ (b < 0)) ? -1 : 1;
    uint32_t ua = (uint32_t)(a < 0 ? -a : a);
    uint32_t ub = (uint32_t)(b < 0 ? -b : b);
    return sign * (int)udivmod32(ua, ub, 0);
}

qr_t __aeabi_idivmod(int a, int b)
{
    qr_t out;
    int sign = ((a < 0) ^ (b < 0)) ? -1 : 1;
    uint32_t ua = (uint32_t)(a < 0 ? -a : a);
    uint32_t ub = (uint32_t)(b < 0 ? -b : b);
    uint32_t rem = 0;
    out.quot = sign * (int)udivmod32(ua, ub, &rem);
    out.rem = (a < 0 ? -(int)rem : (int)rem);
    return out;
}

unsigned __aeabi_uidiv(unsigned a, unsigned b)
{
    return udivmod32(a, b, 0);
}

typedef struct { unsigned quot, rem; } uqr_t;

uqr_t __aeabi_uidivmod(unsigned a, unsigned b)
{
    uqr_t out;
    unsigned rem = 0;
    out.quot = udivmod32((uint32_t)a, (uint32_t)b, (uint32_t *)&rem);
    out.rem = rem;
    return out;
}
