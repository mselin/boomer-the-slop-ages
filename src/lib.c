/* The few helpers gcc expects to find in a C library. */
typedef unsigned long u32;
typedef unsigned short u16;

u32 __mulsi3(u32 a, u32 b);                      /* in fast.S: gcc turns a C one into a call to itself */

u32 __udivsi3(u32 n, u32 d)
{
    u32 q = 0, r = 0;
    int i;
    for (i = 0; i < 32; i++) {
        r = r << 1 | n >> 31;
        n <<= 1;
        q <<= 1;
        if (r >= d) { r -= d; q |= 1; }
    }
    return q;
}

u32 __umodsi3(u32 n, u32 d) { return n - __mulsi3(__udivsi3(n, d), d); }

long __divsi3(long n, long d)
{
    int neg = 0;
    u32 q;
    if (n < 0) { n = -n; neg ^= 1; }
    if (d < 0) { d = -d; neg ^= 1; }
    q = __udivsi3(n, d);
    return neg ? -(long)q : (long)q;
}

long __modsi3(long n, long d) { return n - (long)__mulsi3(__divsi3(n, d), d); }

void *memset(void *p, int c, u32 n)
{
    unsigned char *d = p;
    while (n--) *d++ = c;
    return p;
}

void *memcpy(void *p, const void *q, u32 n)
{
    unsigned char *d = p;
    const unsigned char *s = q;
    while (n--) *d++ = *s++;
    return p;
}
