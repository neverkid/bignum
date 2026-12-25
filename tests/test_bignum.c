/*
 * test_bignum.c - 用 C99 编译的测试
 */
#include <stdio.h>
#include <string.h>
#include "bignum.h"

static int g_pass = 0, g_fail = 0;

#define BUF 64
static uint32_t b1[BUF], b2[BUF], b3[BUF], b4[BUF];

static void chk(const char *name, const char *got, const char *want)
{
    if (strcmp(got, want) == 0) {
        g_pass++;
    } else {
        g_fail++;
        printf("  FAIL %s: got \"%s\" want \"%s\"\n", name, got, want);
    }
}

static void tostr(const bignum_t *n, char *out)
{
    int rc = bignum_to_str(n, out, 128);
    if (rc < 0) {
        strcpy(out, "<ERR>");
    }
}

int main(void)
{
    bignum_t a, b, c, d;
    char s[128];

    bignum_init(&a, b1, BUF);
    bignum_init(&b, b2, BUF);
    bignum_init(&c, b3, BUF);
    bignum_init(&d, b4, BUF);

    /* --- 解析 --- */
    bignum_from_str(&a, "12345");
    tostr(&a, s); chk("parse 12345", s, "12345");
    bignum_from_str(&a, "-98765432109876543210");
    tostr(&a, s); chk("parse big neg", s, "-98765432109876543210");

    /* --- 加法 --- */
    bignum_from_str(&a, "12345678901234567890");
    bignum_from_str(&b, "98765432109876543210");
    bignum_add(&a, &b, &c);
    tostr(&c, s); chk("add big", s, "111111111011111111100");

    bignum_from_str(&a, "-5");
    bignum_from_str(&b, "12");
    bignum_add(&a, &b, &c);
    tostr(&c, s); chk("add -5+12", s, "7");

    bignum_from_str(&a, "5");
    bignum_from_str(&b, "-12");
    bignum_add(&a, &b, &c);
    tostr(&c, s); chk("add 5+-12", s, "-7");

    /* --- 减法 --- */
    bignum_from_str(&a, "100");
    bignum_from_str(&b, "1");
    bignum_sub(&a, &b, &c);
    tostr(&c, s); chk("sub 100-1", s, "99");

    bignum_from_str(&a, "1");
    bignum_from_str(&b, "100");
    bignum_sub(&a, &b, &c);
    tostr(&c, s); chk("sub 1-100", s, "-99");

    /* --- 乘法 --- */
    bignum_from_str(&a, "123456789");
    bignum_from_str(&b, "987654321");
    bignum_mul(&a, &b, &c);
    tostr(&c, s); chk("mul", s, "121932631112635269");

    bignum_from_str(&a, "-7");
    bignum_from_str(&b, "8");
    bignum_mul(&a, &b, &c);
    tostr(&c, s); chk("mul neg", s, "-56");

    bignum_from_str(&a, "123456789123456789123456789");
    bignum_from_str(&b, "0");
    bignum_mul(&a, &b, &c);
    tostr(&c, s); chk("mul zero", s, "0");

    /* --- 除法 --- */
    bignum_from_str(&a, "100");
    bignum_from_str(&b, "7");
    bignum_divmod(&a, &b, &c, &d);
    tostr(&c, s); chk("div quot", s, "14");
    tostr(&d, s); chk("div rem", s, "2");

    bignum_from_str(&a, "-100");
    bignum_from_str(&b, "7");
    bignum_divmod(&a, &b, &c, &d);
    tostr(&c, s); chk("div neg quot (trunc toward 0)", s, "-14");
    tostr(&d, s); chk("div neg rem (sign of dividend)", s, "-2");

    bignum_from_str(&a, "1000000000000000000000000000000000000000");
    bignum_from_str(&b, "1000000000000000000000");
    bignum_divmod(&a, &b, &c, &d);
    tostr(&c, s); chk("div big quot", s, "1000000000000000000");
    tostr(&d, s); chk("div big rem", s, "0");

    /* 除零 */
    bignum_from_str(&a, "5");
    bignum_from_str(&b, "0");
    printf("  divzero rc=%d (want %d)\n", bignum_divmod(&a, &b, &c, &d), BIGNUM_ERR_DIVZERO);

    /* --- 幂 --- */
    bignum_from_str(&a, "2");
    bignum_pow(&a, 100, &c);
    tostr(&c, s); chk("pow 2^100", s, "1267650600228229401496703205376");

    bignum_from_str(&a, "10");
    bignum_pow(&a, 30, &c);
    tostr(&c, s); chk("pow 10^30", s, "1000000000000000000000000000000");

    /* --- 比较 --- */
    bignum_from_str(&a, "-5");
    bignum_from_str(&b, "3");
    printf("  cmp -5 vs 3 = %d (want -1)\n", bignum_cmp(&a, &b));
    if (bignum_cmp(&a, &b) == -1) g_pass++; else g_fail++;

    bignum_from_str(&a, "3");
    bignum_from_str(&b, "3");
    if (bignum_cmp(&a, &b) == 0) g_pass++; else g_fail++;

    /* --- gcd / lcm --- */
    bignum_from_str(&a, "48");
    bignum_from_str(&b, "18");
    bignum_gcd(&a, &b, &c);
    tostr(&c, s); chk("gcd 48,18", s, "6");
    bignum_lcm(&a, &b, &c);
    tostr(&c, s); chk("lcm 48,18", s, "144");

    /* --- 移位 --- */
    bignum_from_str(&a, "1");
    bignum_shl(&a, 100, &c);
    tostr(&c, s); chk("shl 1<<100", s, "1267650600228229401496703205376");
    bignum_shr(&c, 100, &d);
    tostr(&d, s); chk("shr back", s, "1");

    /* --- 位长 --- */
    bignum_from_str(&a, "255");
    printf("  bitlen(255) = %lu (want 8)\n", (unsigned long)bignum_bitlen(&a));
    if (bignum_bitlen(&a) == 8) g_pass++; else g_fail++;

    /* --- 零 --- */
    bignum_zero(&a);
    tostr(&a, s); chk("zero tostr", s, "0");
    if (bignum_is_zero(&a)) g_pass++; else g_fail++;

    printf("\nPASS %d  FAIL %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
