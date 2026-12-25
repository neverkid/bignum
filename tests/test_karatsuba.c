/*
 * test_karatsuba.c - 专门打 Karatsuba 递归路径
 *
 * 分三步：
 *   1. 阈值附近（31/32/33/63/64/65 limb）逐个验
 *   2. 各种长度组合（长短不一，比如 200 x 40）—— 这是切分最容易写错的地方
 *   3. 大数乘出来跟 Python 的 dec 串对
 *
 * 输出格式给上层脚本比对：每行 "a b prod"
 */
#include "bignum.h"

#include <stdio.h>
#include <string.h>

static uint32_t ba[1024], bb[1024], bc[2048];

int main(int argc, char **argv)
{
    bignum_t a, b, c;
    int i;

    bignum_init(&a, ba, 1024);
    bignum_init(&b, bb, 1024);
    bignum_init(&c, bc, 2048);

    if (argc > 1 && strcmp(argv[1], "random") == 0) {
        /*
         * 生成各种长度的随机数，每行输出 a b a*b。
         * 长度组合刻意覆盖：等长、差一倍、差很多倍、奇数长度。
         */
        unsigned seed = 12345;
        static const int lens[] = {
            32, 33, 40, 48, 63, 64, 65, 80, 100, 128, 129, 160, 200, 256, 300, 400
        };
        int nl = (int)(sizeof lens / sizeof lens[0]);
        int x, y;

        for (x = 0; x < nl; x++) {
            for (y = 0; y < nl; y++) {
                int la = lens[x], lb = lens[y];
                int k;
                char sa[4096], sb[4096], sc[8192];

                if (x % 3 != 0 && y % 3 != 0) continue;   /* 抽样，别太慢 */

                /* 造 la / lb 个 limb */
                for (k = 0; k < la; k++) {
                    seed = seed * 1103515245u + 12345u;
                    /* 高位非零，保证长度就是 la */
                    ba[k] = k == la - 1 ? (seed >> 8) | 0x10000000u : seed;
                }
                for (k = 0; k < lb; k++) {
                    seed = seed * 1103515245u + 12345u;
                    bb[k] = k == lb - 1 ? (seed >> 8) | 0x10000000u : seed;
                }
                a.len = (size_t)la; a.sign = 1;
                b.len = (size_t)lb; b.sign = 1;

                bignum_mul(&a, &b, &c);
                bignum_to_str(&a, sa, sizeof sa);
                bignum_to_str(&b, sb, sizeof sb);
                bignum_to_str(&c, sc, sizeof sc);
                printf("%s %s %s\n", sa, sb, sc);
            }
        }
        return 0;
    }

    /* 默认：打印几条阈值附近的用例，由外部脚本验 */
    {
        const char *big1 =
            "123456789012345678901234567890123456789012345678901234567890"
            "123456789012345678901234567890123456789012345678901234567890"
            "123456789012345678901234567890123456789012345678901234567890";
        const char *big2 =
            "987654321098765432109876543210987654321098765432109876543210"
            "987654321098765432109876543210987654321098765432109876543210";

        bignum_from_str(&a, big1);
        bignum_from_str(&b, big2);
        bignum_mul(&a, &b, &c);
        {
            char sc[8192];
            bignum_to_str(&c, sc, sizeof sc);
            printf("BIG %s\n", sc);
        }
        printf("bitlen(a)=%zu bitlen(b)=%zu bitlen(c)=%zu\n",
               bignum_bitlen(&a), bignum_bitlen(&b), bignum_bitlen(&c));
        (void)i;
    }
    return 0;
}
