/*
 * fuzz.c - 随机值交叉验证（输出结果给 Python 对比）
 */
#include <stdio.h>
#include <stdlib.h>
#include "bignum.h"

int main(int argc, char **argv)
{
    int iters = (argc > 1) ? atoi(argv[1]) : 200;
    int i;
    uint32_t ab[512], bb[512], cb[512], db[512];
    bignum_t a, b, c, d;
    unsigned seed = 12345;

    bignum_init(&a, ab, 512);
    bignum_init(&b, bb, 512);
    bignum_init(&c, cb, 512);
    bignum_init(&d, db, 512);

    for (i = 0; i < iters; i++) {
        char sa[256], sb[256];
        char s1[512], s2[512], s3[512];
        int j, la, lb;

        seed = seed * 1103515245u + 12345u;
        la = 1 + (int)(seed % 60);
        seed = seed * 1103515245u + 12345u;
        lb = 1 + (int)(seed % 30);

        for (j = 0; j < la; j++) {
            seed = seed * 1103515245u + 12345u;
            sa[j] = (char)('0' + (seed % 10));
        }
        sa[la] = '\0';
        for (j = 0; j < lb; j++) {
            seed = seed * 1103515245u + 12345u;
            sb[j] = (char)('0' + (seed % 10));
        }
        sb[lb] = '\0';

        bignum_from_str(&a, sa);
        bignum_from_str(&b, sb);

        bignum_add(&a, &b, &c); bignum_to_str(&c, s1, sizeof s1);
        bignum_sub(&a, &b, &c); bignum_to_str(&c, s2, sizeof s2);
        bignum_mul(&a, &b, &c); bignum_to_str(&c, s3, sizeof s3);
        bignum_divmod(&a, &b, &c, &d);
        {
            char q[512], r[512];
            bignum_to_str(&c, q, sizeof q);
            bignum_to_str(&d, r, sizeof r);
            printf("%s %s %s %s %s %s %s\n", sa, sb, s1, s2, s3, q, r);
        }
    }
    return 0;
}
