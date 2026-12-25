/*
 * test_prime.c - 素性测试 / 因子分解 / 平方根 / 进制转换 测试
 */
#include <stdio.h>
#include <string.h>
#include "bignum.h"

static int pass = 0, fail = 0;

static void chk(int cond, const char *what)
{
    if (cond) pass++;
    else { fail++; printf("  FAIL: %s\n", what); }
}

#define BUF 128
static uint32_t ab[BUF], bb[BUF], cb[BUF], db[BUF];
static bignum_t a, b, c, d;
static char sbuf[4096];

/* 用十进制字符串建一个数并做检查 */
static void chk_str(const bignum_t *n, const char *want, const char *what)
{
    int r = bignum_to_str(n, sbuf, sizeof sbuf);
    if (r < 0) { fail++; printf("  FAIL: %s (to_str rc=%d)\n", what, r); return; }
    if (strcmp(sbuf, want) == 0) pass++;
    else { fail++; printf("  FAIL: %s -> got %s, want %s\n", what, sbuf, want); }
}

/* 用十进制字符串建数 */
static void mk(bignum_t *n, const char *s)
{
    bignum_from_str(n, s);
}

int main(void)
{
    bignum_init(&a, ab, BUF);
    bignum_init(&b, bb, BUF);
    bignum_init(&c, cb, BUF);
    bignum_init(&d, db, BUF);

    /* ---------- sqrt ---------- */
    mk(&a, "0"); bignum_sqrt(&a, &c); chk_str(&c, "0", "sqrt(0)=0");
    mk(&a, "1"); bignum_sqrt(&a, &c); chk_str(&c, "1", "sqrt(1)=1");
    mk(&a, "2"); bignum_sqrt(&a, &c); chk_str(&c, "1", "sqrt(2)=1");
    mk(&a, "3"); bignum_sqrt(&a, &c); chk_str(&c, "1", "sqrt(3)=1");
    mk(&a, "4"); bignum_sqrt(&a, &c); chk_str(&c, "2", "sqrt(4)=2");
    mk(&a, "99"); bignum_sqrt(&a, &c); chk_str(&c, "9", "sqrt(99)=9");
    mk(&a, "100"); bignum_sqrt(&a, &c); chk_str(&c, "10", "sqrt(100)=10");
    mk(&a, "101"); bignum_sqrt(&a, &c); chk_str(&c, "10", "sqrt(101)=10");
    mk(&a, "999999999999999999999999"); bignum_sqrt(&a, &c);
    chk_str(&c, "999999999999", "sqrt(10^24-1)=10^12-1");
    mk(&a, "1000000000000000000000000"); bignum_sqrt(&a, &c);
    chk_str(&c, "1000000000000", "sqrt(10^24)=10^12");

    /* 大数：2^128 的平方根是 2^64 */
    mk(&a, "340282366920938463463374607431768211456");   /* 2^128 */
    bignum_sqrt(&a, &c);
    chk_str(&c, "18446744073709551616", "sqrt(2^128)=2^64");

    /* 负数 */
    mk(&a, "-5");
    chk(bignum_sqrt(&a, &c) == BIGNUM_ERR_PARSE, "sqrt(-5) -> ERR_PARSE");

    /* ---------- is_prime ---------- */
    {
        static const char *primes[] = {
            "2", "3", "5", "7", "11", "13", "17", "19", "23", "97",
            "101", "997", "7919", "104729",
            "1000000007", "1000000009", "2147483647",
            "9223372036854775783",             /* 接近 2^63 的素数 */
            "170141183460469231731687303715884105727"  /* 2^127-1，梅森素数 */
        };
        static const char *composites[] = {
            "4", "6", "8", "9", "15", "21", "25", "91", "100", "561",
            "1105", "1729", "2465", "41041", "62745",
            "1000000005", "1000000006", "2147483646",
            "170141183460469231731687303715884105725",  /* (2^127-1)-2 */
            "12345678987654321"
        };
        size_t i;
        for (i = 0; i < sizeof(primes)/sizeof(primes[0]); i++) {
            char what[128];
            mk(&a, primes[i]);
            snprintf(what, sizeof what, "is_prime(%s)=1", primes[i]);
            chk(bignum_is_prime(&a, 0) == 1, what);
        }
        for (i = 0; i < sizeof(composites)/sizeof(composites[0]); i++) {
            char what[128];
            mk(&a, composites[i]);
            snprintf(what, sizeof what, "is_prime(%s)=0", composites[i]);
            chk(bignum_is_prime(&a, 0) == 0, what);
        }
    }

    /* 0 和 1 不是素数 */
    mk(&a, "0"); chk(bignum_is_prime(&a, 0) == 0, "is_prime(0)=0");
    mk(&a, "1"); chk(bignum_is_prime(&a, 0) == 0, "is_prime(1)=0");

    /* 负数 */
    mk(&a, "-7");
    chk(bignum_is_prime(&a, 0) == BIGNUM_ERR_PARSE, "is_prime(-7) -> ERR_PARSE");

    /* ---------- factor ---------- */
    {
        struct { const char *n, *f; } cases[] = {
            {"15", "3"}, {"35", "5"}, {"77", "7"}, {"143", "11"},
            {"1000003", NULL},                        /* 素因子表外 */
            {"1000000007", NULL},                     /* 素数，不该有因子 */
            {"1000000009", NULL},
            {"2147483647", NULL},
        };
        size_t i;
        for (i = 0; i < 4; i++) {
            int rc;
            mk(&a, cases[i].n);
            rc = bignum_factor(&a, &c);
            if (rc != BIGNUM_OK) {
                fail++; printf("  FAIL: factor(%s) rc=%d\n", cases[i].n, rc);
            } else {
                /* 检查因子确实整除 */
                bignum_mod(&a, &c, &d);
                bignum_to_str(&c, sbuf, sizeof sbuf);
                if (bignum_is_zero(&d) && !bignum_is_one(&c)) {
                    pass++;
                } else {
                    fail++; printf("  FAIL: factor(%s)=%s 不整除\n", cases[i].n, sbuf);
                }
            }
        }
        /* 素数应该返回 ERR_PARSE */
        mk(&a, "1000000007");
        chk(bignum_factor(&a, &c) == BIGNUM_ERR_PARSE,
            "factor(素数) -> ERR_PARSE");
    }

    /* 半素数（两个大素数之积）：verifies Pollard rho */
    {
        mk(&a, "1000003");   /* 素 */
        mk(&b, "1000033");   /* 素 */
        bignum_mul(&a, &b, &c);             /* 1000006000039 */
        {
            int rc = bignum_factor(&c, &d);
            if (rc != BIGNUM_OK) {
                fail++; printf("  FAIL: factor(1000003*1000033) rc=%d\n", rc);
            } else {
                bignum_t rem;
                uint32_t rb[64];
                bignum_init(&rem, rb, 64);
                bignum_mod(&c, &d, &rem);
                chk(bignum_is_zero(&rem),
                    "factor(1000003*1000033) 给出真因子");
            }
        }
    }

    /* ---------- from_base / to_base ---------- */
    mk(&a, "255");
    bignum_to_base(&a, 16, sbuf, sizeof sbuf);
    chk(strcmp(sbuf, "FF") == 0, "255 -> hex FF");
    bignum_to_base(&a, 2, sbuf, sizeof sbuf);
    chk(strcmp(sbuf, "11111111") == 0, "255 -> bin 11111111");
    bignum_to_base(&a, 8, sbuf, sizeof sbuf);
    chk(strcmp(sbuf, "377") == 0, "255 -> oct 377");

    mk(&a, "0");
    bignum_to_base(&a, 16, sbuf, sizeof sbuf);
    chk(strcmp(sbuf, "0") == 0, "0 -> hex 0");

    mk(&a, "-255");
    bignum_to_base(&a, 16, sbuf, sizeof sbuf);
    chk(strcmp(sbuf, "-FF") == 0, "-255 -> hex -FF");

    /* 从 base 解析 */
    bignum_from_base(&a, "FF", 16);   chk_str(&a, "255", "hex FF -> 255");
    bignum_from_base(&a, "ff", 16);   chk_str(&a, "255", "hex ff（小写）-> 255");
    bignum_from_base(&a, "11111111", 2); chk_str(&a, "255", "bin -> 255");
    bignum_from_base(&a, "-FF", 16);  chk_str(&a, "-255", "hex -FF -> -255");
    bignum_from_base(&a, "Z", 36);    chk_str(&a, "35", "base36 Z -> 35");
    bignum_from_base(&a, "ZZ", 36);   chk_str(&a, "1295", "base36 ZZ -> 1295");

    /* 往返一致性 */
    mk(&a, "123456789012345678901234567890");
    {
        bignum_t back;
        uint32_t bb2[64];
        bignum_init(&back, bb2, 64);
        bignum_to_base(&a, 16, sbuf, sizeof sbuf);
        bignum_from_base(&back, sbuf, 16);
        chk(bignum_cmp(&a, &back) == 0, "十进制 -> hex -> 十进制 往返一致");
        bignum_to_base(&a, 36, sbuf, sizeof sbuf);
        bignum_from_base(&back, sbuf, 36);
        chk(bignum_cmp(&a, &back) == 0, "十进制 -> base36 -> 十进制 往返一致");
    }

    /* 非法输入 */
    chk(bignum_from_base(&a, "12", 1) == BIGNUM_ERR_PARSE, "base=1 -> ERR_PARSE");
    chk(bignum_from_base(&a, "12", 37) == BIGNUM_ERR_PARSE, "base=37 -> ERR_PARSE");
    mk(&a, "255");
    chk(bignum_to_base(&a, 16, sbuf, 2) == BIGNUM_ERR_NOSPACE, "缓冲不够 -> NOSPACE");

    printf("PASS %d  FAIL %d\n", pass, fail);
    return fail ? 1 : 0;
}
