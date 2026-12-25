/*
 * test_kara_boundary.c - Karatsuba 阈值边界专打
 *
 * 阈值是 KARA_THRESHOLD=32，但实际切换条件是 an>=64 && bn>=64。
 * 所以最危险的是 63/64/65 这几个值。这里逐一对。
 *
 * 输出：每行 "a b prod"，交给 build.sh 里的 Python 核。
 */
#include "bignum.h"

#include <stdio.h>

static uint32_t ba[1024], bb[1024], bc[2048];

/* 造一个恰好 nlimbs 个 limb 的数，值由 seed 决定 */
static void make(bignum_t *x, uint32_t *buf, int nlimbs, unsigned seed)
{
    int k;
    bignum_init(x, buf, 1024);
    for (k = 0; k < nlimbs; k++) {
        seed = seed * 1103515245u + 12345u;
        buf[k] = seed;
    }
    /* 最高位非零，保证 length 真的是 nlimbs */
    buf[nlimbs - 1] = (seed >> 8) | 0x40000000u;
    x->len = (size_t)nlimbs;
    x->sign = 1;
}

int main(void)
{
    static const int sizes[] = {1, 2, 4, 8, 16, 31, 32, 33, 63, 64, 65, 127, 128, 129, 200};
    int ns = (int)(sizeof sizes / sizeof sizes[0]);
    int i, j;

    for (i = 0; i < ns; i++) {
        for (j = 0; j < ns; j++) {
            bignum_t a, b, c;
            char sa[4096], sb[4096], sc[8192];

            make(&a, ba, sizes[i], (unsigned)(1000 + i * 37 + j));
            make(&b, bb, sizes[j], (unsigned)(2000 + j * 91 + i));
            bignum_init(&c, bc, 2048);

            if (bignum_mul(&a, &b, &c) != BIGNUM_OK) {
                printf("ERR %d %d\n", sizes[i], sizes[j]);
                continue;
            }
            bignum_to_str(&a, sa, sizeof sa);
            bignum_to_str(&b, sb, sizeof sb);
            bignum_to_str(&c, sc, sizeof sc);
            printf("%s %s %s\n", sa, sb, sc);
        }
    }
    return 0;
}
