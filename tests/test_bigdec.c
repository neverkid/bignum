/*
 * test_bigdec.c - 十进制浮点测试
 */
#include <stdio.h>
#include <string.h>
#include "bigdec.h"

static int g_pass = 0, g_fail = 0;
static uint32_t A[512], B[512], C[512], D[512];

static void chk(const char *name, const char *got, const char *want)
{
    if (strcmp(got, want) == 0) g_pass++;
    else { g_fail++; printf("  FAIL %s: got \"%s\" want \"%s\"\n", name, got, want); }
}

int main(void)
{
    bigdec_t a, b, c;
    char s[512];

    bigdec_init(&a, A, 512);
    bigdec_init(&b, B, 512);
    bigdec_init(&c, C, 512);
    (void)D;

    /* 解析 */
    bigdec_from_str(&a, "3.14");
    bigdec_to_str(&a, s, sizeof s); chk("parse 3.14", s, "3.14");

    bigdec_from_str(&a, "-0.001");
    bigdec_to_str(&a, s, sizeof s); chk("parse -0.001", s, "-0.001");

    bigdec_from_str(&a, "123");
    bigdec_to_str(&a, s, sizeof s); chk("parse int", s, "123");

    bigdec_from_str(&a, "0");
    bigdec_to_str(&a, s, sizeof s); chk("parse zero", s, "0");

    /* 0.1 + 0.2 == 0.3 —— 十进制浮点的招牌 */
    bigdec_from_str(&a, "0.1");
    bigdec_from_str(&b, "0.2");
    bigdec_add(&a, &b, &c);
    bigdec_to_str(&c, s, sizeof s); chk("0.1+0.2", s, "0.3");

    /* 1.5 + 2.25 */
    bigdec_from_str(&a, "1.5");
    bigdec_from_str(&b, "2.25");
    bigdec_add(&a, &b, &c);
    bigdec_to_str(&c, s, sizeof s); chk("1.5+2.25", s, "3.75");

    /* 减法 */
    bigdec_from_str(&a, "1.5");
    bigdec_from_str(&b, "0.25");
    bigdec_sub(&a, &b, &c);
    bigdec_to_str(&c, s, sizeof s); chk("1.5-0.25", s, "1.25");

    /* 乘法 */
    bigdec_from_str(&a, "1.5");
    bigdec_from_str(&b, "2.25");
    bigdec_mul(&a, &b, &c);
    bigdec_to_str(&c, s, sizeof s); chk("1.5*2.25", s, "3.375");

    /* 除法 */
    bigdec_from_str(&a, "1");
    bigdec_from_str(&b, "3");
    bigdec_div(&a, &b, &c, 10);
    bigdec_to_str(&c, s, sizeof s); chk("1/3 @10", s, "0.3333333333");

    bigdec_from_str(&a, "2");
    bigdec_from_str(&b, "4");
    bigdec_div(&a, &b, &c, 4);
    bigdec_to_str(&c, s, sizeof s); chk("2/4 @4", s, "0.5");

    /* 比较 */
    bigdec_from_str(&a, "1.5");
    bigdec_from_str(&b, "1.50");
    if (bigdec_cmp(&a, &b) == 0) g_pass++; else { g_fail++; printf("  FAIL cmp equal\n"); }

    bigdec_from_str(&a, "1.5");
    bigdec_from_str(&b, "1.4999");
    if (bigdec_cmp(&a, &b) == 1) g_pass++; else { g_fail++; printf("  FAIL cmp gt\n"); }

    /* 负数 */
    bigdec_from_str(&a, "-2.5");
    bigdec_from_str(&b, "1.5");
    bigdec_add(&a, &b, &c);
    bigdec_to_str(&c, s, sizeof s); chk("-2.5+1.5", s, "-1");

    /* 大数小数 */
    bigdec_from_str(&a, "12345678901234567890.12345");
    bigdec_to_str(&a, s, sizeof s); chk("parse big dec", s, "12345678901234567890.12345");

    /* 整数转 */
    bigdec_from_i64(&a, -42);
    bigdec_to_str(&a, s, sizeof s); chk("from_i64", s, "-42");
    {
        int64_t v = 0;
        bigdec_from_str(&a, "3.9");
        bigdec_to_i64(&a, &v);
        if (v == 3) g_pass++; else { g_fail++; printf("  FAIL to_i64 got %lld\n", (long long)v); }
    }

    /* 精度：0.1 相加 10 次 == 1 */
    {
        bigdec_t acc, one;
        uint32_t ab[512], ob[512];
        int k;
        bigdec_init(&acc, ab, 512);
        bigdec_init(&one, ob, 512);
        bigdec_from_str(&one, "0.1");
        bigdec_from_i64(&acc, 0);
        for (k = 0; k < 10; k++) bigdec_add(&acc, &one, &acc);
        bigdec_to_str(&acc, s, sizeof s); chk("0.1 x10", s, "1");
    }

    printf("\nPASS %d  FAIL %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
