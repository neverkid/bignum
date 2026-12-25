/*
 * test_bigcomplex.c - 复数测试
 */
#include <stdio.h>
#include <string.h>
#include "bigcomplex.h"

static int g_pass = 0, g_fail = 0;
static uint32_t R1[512], I1[512], R2[512], I2[512], R3[512], I3[512];

static void chk(const char *name, const char *got, const char *want)
{
    if (strcmp(got, want) == 0) g_pass++;
    else { g_fail++; printf("  FAIL %s: got \"%s\" want \"%s\"\n", name, got, want); }
}

int main(void)
{
    bigcomplex_t a, b, c;
    char s[512];

    bigcomplex_init(&a, R1, I1, 512);
    bigcomplex_init(&b, R2, I2, 512);
    bigcomplex_init(&c, R3, I3, 512);

    /* 解析 */
    bigcomplex_from_str(&a, "1+2i");
    bigcomplex_to_str(&a, s, sizeof s); chk("parse 1+2i", s, "1+2i");

    bigcomplex_from_str(&a, "1-2i");
    bigcomplex_to_str(&a, s, sizeof s); chk("parse 1-2i", s, "1-2i");

    bigcomplex_from_str(&a, "3");
    bigcomplex_to_str(&a, s, sizeof s); chk("parse 3", s, "3");

    bigcomplex_from_str(&a, "2i");
    bigcomplex_to_str(&a, s, sizeof s); chk("parse 2i", s, "0+2i");

    bigcomplex_from_str(&a, "i");
    bigcomplex_to_str(&a, s, sizeof s); chk("parse i", s, "0+1i");

    bigcomplex_from_str(&a, "-i");
    bigcomplex_to_str(&a, s, sizeof s); chk("parse -i", s, "0-1i");

    bigcomplex_from_str(&a, "1+i");
    bigcomplex_to_str(&a, s, sizeof s); chk("parse 1+i", s, "1+1i");

    bigcomplex_from_str(&a, "-1-2i");
    bigcomplex_to_str(&a, s, sizeof s); chk("parse -1-2i", s, "-1-2i");

    /* 加法 */
    bigcomplex_from_str(&a, "1+2i");
    bigcomplex_from_str(&b, "3+4i");
    bigcomplex_add(&a, &b, &c);
    bigcomplex_to_str(&c, s, sizeof s); chk("add", s, "4+6i");

    /* 减法 */
    bigcomplex_sub(&a, &b, &c);
    bigcomplex_to_str(&c, s, sizeof s); chk("sub", s, "-2-2i");

    /* 乘法：(1+2i)(3+4i) = 3+4i+6i+8i^2 = 3+10i-8 = -5+10i */
    bigcomplex_mul(&a, &b, &c);
    bigcomplex_to_str(&c, s, sizeof s); chk("mul (1+2i)(3+4i)", s, "-5+10i");

    /* 复数除法：(1+2i)/(3+4i) = ((1+2i)(3-4i))/25 = (3-4i+6i-8i^2)/25 = (11+2i)/25 = 0.44+0.08i */
    bigcomplex_div(&a, &b, &c, 4);
    bigcomplex_to_str(&c, s, sizeof s); chk("div (1+2i)/(3+4i) @4", s, "0.44+0.08i");

    /* 共轭 */
    bigcomplex_from_str(&a, "3+4i");
    bigcomplex_conj(&a, &c);
    bigcomplex_to_str(&c, s, sizeof s); chk("conj 3+4i", s, "3-4i");

    /* 模的平方：|3+4i|^2 = 25 */
    {
        bigdec_t n;
        uint32_t nb[512];
        bigdec_init(&n, nb, 512);
        bigcomplex_norm(&a, &n, 4);
        bigdec_to_str(&n, s, sizeof s); chk("norm |3+4i|^2", s, "25");
    }

    /* 虚数单位平方 = -1 */
    bigcomplex_from_str(&a, "i");
    bigcomplex_mul(&a, &a, &c);
    bigcomplex_to_str(&c, s, sizeof s); chk("i*i", s, "-1");

    printf("\nPASS %d  FAIL %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
