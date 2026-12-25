/*
 * test_bigpoly.c - 多项式测试
 */
#include <stdio.h>
#include <string.h>
#include "bigpoly.h"

static int g_pass = 0, g_fail = 0;
#define PBUF_SZ (BIGPOLY_MAX_TERMS * 128)
static uint32_t P1[PBUF_SZ], P2[PBUF_SZ], P3[PBUF_SZ], P4[PBUF_SZ];

static void chk(const char *name, const char *got, const char *want)
{
    if (strcmp(got, want) == 0) g_pass++;
    else { g_fail++; printf("  FAIL %s: got \"%s\" want \"%s\"\n", name, got, want); }
}

int main(void)
{
    bigpoly_t a, b, c, d;
    char s[1024];

    bigpoly_init(&a, P1, 128);
    bigpoly_init(&b, P2, 128);
    bigpoly_init(&c, P3, 128);
    bigpoly_init(&d, P4, 128);

    /* 解析 */
    bigpoly_from_str(&a, "3x^2+2x-1");
    bigpoly_to_str(&a, s, sizeof s); chk("parse 3x^2+2x-1", s, "3x^2+2x-1");
    if (bigpoly_degree(&a) == 2) g_pass++; else { g_fail++; printf("  FAIL degree\n"); }

    bigpoly_from_str(&a, "x^3-1");
    bigpoly_to_str(&a, s, sizeof s); chk("parse x^3-1", s, "x^3-1");

    bigpoly_from_str(&a, "5");
    bigpoly_to_str(&a, s, sizeof s); chk("parse const", s, "5");

    bigpoly_from_str(&a, "x");
    bigpoly_to_str(&a, s, sizeof s); chk("parse x", s, "x");

    bigpoly_from_str(&a, "2x");
    bigpoly_to_str(&a, s, sizeof s); chk("parse 2x", s, "2x");

    bigpoly_from_str(&a, "-x^2+1");
    bigpoly_to_str(&a, s, sizeof s); chk("parse -x^2+1", s, "-x^2+1");

    /* 加法：(3x^2+2x-1) + (x^3-1) = x^3+3x^2+2x-2 */
    bigpoly_from_str(&a, "3x^2+2x-1");
    bigpoly_from_str(&b, "x^3-1");
    bigpoly_add(&a, &b, &c);
    bigpoly_to_str(&c, s, sizeof s); chk("add", s, "x^3+3x^2+2x-2");

    /* 减法 */
    bigpoly_sub(&a, &b, &c);
    bigpoly_to_str(&c, s, sizeof s); chk("sub", s, "-x^3+3x^2+2x");

    /* 乘法：(x+1)(x-1) = x^2-1 */
    bigpoly_from_str(&a, "x+1");
    bigpoly_from_str(&b, "x-1");
    bigpoly_mul(&a, &b, &c);
    bigpoly_to_str(&c, s, sizeof s); chk("mul (x+1)(x-1)", s, "x^2-1");

    /* 乘法：(2x+3)(4x+5) = 8x^2+22x+15 */
    bigpoly_from_str(&a, "2x+3");
    bigpoly_from_str(&b, "4x+5");
    bigpoly_mul(&a, &b, &c);
    bigpoly_to_str(&c, s, sizeof s); chk("mul (2x+3)(4x+5)", s, "8x^2+22x+15");

    /* 求值：p(x)=x^2+2x+1, x=3 -> 16 */
    bigpoly_from_str(&a, "x^2+2x+1");
    {
        bigdec_t x, y;
        uint32_t xb[256], yb[256];
        bigdec_init(&x, xb, 256);
        bigdec_init(&y, yb, 256);
        bigdec_from_i64(&x, 3);
        bigpoly_eval(&a, &x, &y);
        bigdec_to_str(&y, s, sizeof s); chk("eval (x^2+2x+1) @3", s, "16");
    }

    /* 多项式除法：(x^2-1)/(x-1) = x+1 ... 精确 */
    bigpoly_from_str(&a, "x^2-1");
    bigpoly_from_str(&b, "x-1");
    bigpoly_divmod(&a, &b, &c, &d, 4);
    bigpoly_to_str(&c, s, sizeof s); chk("poly div q", s, "x+1");
    bigpoly_to_str(&d, s, sizeof s); chk("poly div r", s, "0");

    /* 带余数除法：(x^2+1)/(x-1) = x+1 余 2 */
    bigpoly_from_str(&a, "x^2+1");
    bigpoly_from_str(&b, "x-1");
    bigpoly_divmod(&a, &b, &c, &d, 4);
    bigpoly_to_str(&c, s, sizeof s); chk("poly div q2", s, "x+1");
    bigpoly_to_str(&d, s, sizeof s); chk("poly div r2", s, "2");

    /* 导数：d/dx(x^3+2x^2+3x+4) = 3x^2+4x+3 */
    bigpoly_from_str(&a, "x^3+2x^2+3x+4");
    bigpoly_deriv(&a, &c);
    bigpoly_to_str(&c, s, sizeof s); chk("deriv", s, "3x^2+4x+3");

    printf("\nPASS %d  FAIL %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
