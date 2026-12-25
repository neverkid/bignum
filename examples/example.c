/*
 * example.c - 大数运算演示
 * 典型的嵌入式用法：缓冲区自己给，库不分配内存。
 */
#include <stdio.h>
#include "bignum.h"

int main(void)
{
    uint32_t buf_a[64], buf_b[64], buf_c[64], buf_d[64];
    bignum_t a, b, c, d;
    char s[256];

    bignum_init(&a, buf_a, 64);
    bignum_init(&b, buf_b, 64);
    bignum_init(&c, buf_c, 64);
    bignum_init(&d, buf_d, 64);

    /* 两个 100 位的数相乘 */
    bignum_from_str(&a, "123456789012345678901234567890");
    bignum_from_str(&b, "987654321098765432109876543210");
    bignum_mul(&a, &b, &c);
    bignum_to_str(&c, s, sizeof s);
    printf("a * b = %s\n", s);

    /* 算阶乘 100! */
    {
        bignum_t acc, i;
        uint32_t ab[64], ib[16];
        int k;
        bignum_init(&acc, ab, 64);
        bignum_init(&i, ib, 16);
        bignum_from_i64(&acc, 1);
        for (k = 2; k <= 100; k++) {
            bignum_from_i64(&i, k);
            bignum_mul(&acc, &i, &acc);
        }
        bignum_to_str(&acc, s, sizeof s);
        printf("100! = %s\n", s);
    }

    /* 最大公约数 */
    bignum_from_str(&a, "1000000000000000000000000000000");
    bignum_from_str(&b, "750000000000000000000000000");
    bignum_gcd(&a, &b, &c);
    bignum_to_str(&c, s, sizeof s);
    printf("gcd = %s\n", s);

    /* 同余：2^(10^9+6) mod (10^9+7) —— 费马小定理，应该给 1 */
    {
        bignum_t e2;
        uint32_t eb2[16];
        bignum_init(&e2, eb2, 16);
        bignum_from_i64(&a, 2);
        bignum_from_i64(&e2, 1000000006);
        bignum_from_str(&b, "1000000007");
        bignum_powmod(&a, &e2, &b, &c);
        bignum_to_str(&c, s, sizeof s);
        printf("2^1000000006 mod 1000000007 = %s\n", s);
    }

    /* (-100) mod 7：mod_pos 给 5，bignum_mod 给 -2 */
    {
        bignum_from_i64(&a, -100);
        bignum_from_i64(&b, 7);
        bignum_mod_pos(&a, &b, &c);
        bignum_to_str(&c, s, sizeof s);
        printf("(-100) mod_pos 7 = %s\n", s);
    }

    return 0;
}
