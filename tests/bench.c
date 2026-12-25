/*
 * bench.c - 乘法速度对照
 *
 *   gcc -std=c99 -O2 -I include src/bignum.c tests/bench.c -o /tmp/bn_bench
 *   /tmp/bn_bench
 *
 * 想做「学校算法 vs Karatsuba」的对照，把 src/bignum.c 里的
 * KARA_THRESHOLD 改成 100000 再编一遍即可（或 -DKARA_THRESHOLD=100000）。
 *
 * 注意：n 不能超过 1024 —— bignum_mul 的中转区是 2048 limb，
 * 1024×1024 正好吃满，再大就返回 BIGNUM_ERR_NOSPACE。
 */
#include "bignum.h"

#include <stdio.h>
#include <time.h>

static uint32_t ba[2048], bb[2048], bc[4096];

static void make(bignum_t *x, uint32_t *buf, int n, unsigned seed)
{
    int k;
    bignum_init(x, buf, 2048);
    for (k = 0; k < n; k++) {
        seed = seed * 1103515245u + 12345u;
        buf[k] = seed;
    }
    buf[n - 1] = (seed >> 8) | 0x40000000u;
    x->len = (size_t)n;
    x->sign = 1;
}

int main(void)
{
    static const int sizes[] = {32, 64, 128, 256, 512, 1024};
    int ns = (int)(sizeof sizes / sizeof sizes[0]);
    int s;

    for (s = 0; s < ns; s++) {
        bignum_t a, b, c;
        int reps = sizes[s] >= 512 ? 100 : 2000;
        int rc, r;
        clock_t t0, t1;

        make(&a, ba, sizes[s], 7);
        make(&b, bb, sizes[s], 13);
        bignum_init(&c, bc, 4096);

        rc = bignum_mul(&a, &b, &c);
        if (rc != BIGNUM_OK) {
            printf("n=%4d  rc=%d (skip)\n", sizes[s], rc);
            continue;
        }
        /* 热身都跑不完（n=1024 时 4096 的 c 装得下 2048，OK） */
        for (r = 0; r < reps; r++) {
            bignum_mul(&a, &b, &c);
        }
        t0 = clock();
        for (r = 0; r < reps; r++) {
            bignum_mul(&a, &b, &c);
        }
        t1 = clock();
        {
            /* 防止被优化掉 */
            volatile int sink = (int)c.len;
            (void)sink;
        }
        printf("n=%4d limbs   %8.2f us/mul\n", sizes[s],
               (double)(t1 - t0) / CLOCKS_PER_SEC * 1e6 / reps);
    }
    return 0;
}
