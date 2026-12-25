/*
 * test_div_big.c - Knuth D 专项验证
 *
 * 逐位长除和 Knuth D 的结果必须完全相同。这里重点打几类：
 *   1. 除数只有 1 limb（走 udivmod_1）—— 测快速路径
 *   2. 除数 2+ limb（走 Knuth D）
 *   3. 触发 qhat 回退的构造（高位接近 2^32-1，第二高位很小）
 *   4. 商为 0 / 商等于被除数 / 结束余数为 0
 *   5. 各种长度组合（an 远大于 bn、几乎相等、an 比 bn 小）
 *
 * 输出每行 "a b q r"，交给 build.sh 里的 Python 核。
 */
#include "bignum.h"

#include <stdio.h>

static uint32_t ba[512], bb[512], bq[512], br[512];

static void make(bignum_t *x, uint32_t *buf, int n, unsigned seed)
{
    int k;
    bignum_init(x, buf, 512);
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
    int la;
    static const int sizes[] = {1, 2, 3, 4, 8, 16, 31, 32, 33, 63, 64, 65, 100, 128, 129, 200};
    int ns = (int)(sizeof sizes / sizeof sizes[0]);
    int i, j;

    for (i = 0; i < ns; i++) {
        for (j = 0; j < ns; j++) {
            bignum_t a, b, q, r;
            char sa[4096], sb[4096], sq[4096], sr[4096];

            /* 只抽一部分：ns^2 = 256 组已经够了 */
            if ((i + j) % 2) continue;

            make(&a, ba, sizes[i], (unsigned)(11 + i * 7 + j));
            make(&b, bb, sizes[j], (unsigned)(53 + j * 13 + i));
            bignum_init(&q, bq, 512);
            bignum_init(&r, br, 512);

            if (bignum_divmod(&a, &b, &q, &r) != BIGNUM_OK) {
                printf("ERR %d %d\n", sizes[i], sizes[j]);
                continue;
            }
            bignum_to_str(&a, sa, sizeof sa);
            bignum_to_str(&b, sb, sizeof sb);
            bignum_to_str(&q, sq, sizeof sq);
            bignum_to_str(&r, sr, sizeof sr);
            printf("%s %s %s %s\n", sa, sb, sq, sr);
        }
    }

    /*
     * 专门构造「qhat 估大」的用例：
     * 除数的高位尽量小、第二位大，让 qhat 的估计容易偏高。
     * 这里直接手造 limb。
     */
    for (la = 2; la <= 6; la++) {
        bignum_t a, b, q, r;
        int k;
        bignum_init(&a, ba, 512);
        bignum_init(&b, bb, 512);
        bignum_init(&q, bq, 512);
        bignum_init(&r, br, 512);

        /* b 的高 limb = 1（很小），低 limb = 0xffffffff（很大） */
        for (k = 0; k < la; k++) bb[k] = 0xffffffffu;
        bb[la - 1] = 1;
        b.len = (size_t)la;

        /* a 是 b 的若干倍再加一点 */
        for (k = 0; k < la + 1; k++) ba[k] = 0xffffffffu;
        ba[la] = 0x80000000u;
        a.len = (size_t)(la + 1);

        if (bignum_divmod(&a, &b, &q, &r) != BIGNUM_OK) continue;
        {
            char sa2[4096], sb2[4096], sq2[4096], sr2[4096];
            bignum_to_str(&a, sa2, sizeof sa2);
            bignum_to_str(&b, sb2, sizeof sb2);
            bignum_to_str(&q, sq2, sizeof sq2);
            bignum_to_str(&r, sr2, sizeof sr2);
            printf("%s %s %s %s\n", sa2, sb2, sq2, sr2);
        }
    }

    /* 边界：a == b（商 1 余 0）、a < b（商 0 余 a） */
    {
        bignum_t a, b, q, r;
        char sa[4096], sb[4096], sq[4096], sr[4096];
        make(&a, ba, 20, 999);
        make(&b, bb, 20, 999);
        bignum_init(&q, bq, 512);
        bignum_init(&r, br, 512);
        bignum_divmod(&a, &b, &q, &r);
        bignum_to_str(&a, sa, sizeof sa);
        bignum_to_str(&b, sb, sizeof sb);
        bignum_to_str(&q, sq, sizeof sq);
        bignum_to_str(&r, sr, sizeof sr);
        printf("%s %s %s %s\n", sa, sb, sq, sr);

        make(&b, bb, 25, 4242);   /* b 比 a 长 */
        bignum_divmod(&a, &b, &q, &r);
        bignum_to_str(&a, sa, sizeof sa);
        bignum_to_str(&b, sb, sizeof sb);
        bignum_to_str(&q, sq, sizeof sq);
        bignum_to_str(&r, sr, sizeof sr);
        printf("%s %s %s %s\n", sa, sb, sq, sr);
    }

    return 0;
}
